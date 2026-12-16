import json
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

try:
    from evaluate_transcripts import load_manifest, transcript_quality
except ModuleNotFoundError as error:
    if error.name not in {"httpx", "jiwer", "phoenix"}:
        raise
    raise unittest.SkipTest("Install requirements-eval.txt to run transcript evaluation tests.") from error


class TranscriptEvaluationTests(unittest.TestCase):
    def test_scoring_ignores_formatting_and_keeps_polish_diacritics(self):
        expected = {"reference": "Żółć, dźwięk!"}
        self.assertEqual(transcript_quality("Z\u0307O\u0301ŁC\u0301 DŹWIĘK", expected)[0]["score"], 0)
        self.assertEqual(transcript_quality("Zolc dźwięk", expected)[0]["score"], 0.5)

    def test_wrapped_and_tab_separated_text_scores_by_word(self):
        expected = {"reference": "Ala\u00a0ma\ndużego\tkota"}
        complete = transcript_quality("Ala ma dużego kota", expected)
        truncated = transcript_quality("Ala ma", expected)
        self.assertEqual([row["score"] for row in complete], [0, 0])
        self.assertEqual([row["score"] for row in truncated], [0.5, 2])

    def test_ending_omissions_distinguish_truncation_from_a_middle_gap(self):
        expected = {"reference": "Ala ma dużego kota"}
        self.assertEqual(transcript_quality("Ala ma", expected)[1]["score"], 2)
        self.assertEqual(transcript_quality("Ala ma kota", expected)[1]["score"], 0)

    def test_empty_and_repeated_outputs_are_scored_without_trimming(self):
        expected = {"reference": "Ala ma kota"}
        self.assertEqual([row["score"] for row in transcript_quality("", expected)], [1, 3])
        repeated = "Ala ma kota Ala ma kota Ala ma kota"
        self.assertEqual([row["score"] for row in transcript_quality(repeated, expected)], [2, 0])

    def test_manifest_requires_every_run_to_cover_the_same_clips(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "eval.json"
            (path.parent / "reference.txt").write_text("Ala ma kota", encoding="utf-8")
            path.write_text(json.dumps({
                "dataset": "polish",
                "references": {"clip": "reference.txt"},
                "runs": {"gemini": {"different-clip": "gemini.txt"}},
            }), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "exactly the clips in references"):
                load_manifest(path)

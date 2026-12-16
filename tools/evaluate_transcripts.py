"""Compare saved transcripts with reference text in a local Phoenix server."""

import argparse
import hashlib
import json
import unicodedata
from datetime import UTC, datetime
from pathlib import Path

import httpx
from jiwer import process_words
from phoenix.client import Client


def normalize(text):
    text = unicodedata.normalize("NFC", text.casefold())
    text = "".join(" " if unicodedata.category(char).startswith("P") else char for char in text)
    return " ".join(text.split())


def transcript_quality(output, expected):
    alignment = process_words(normalize(expected["reference"]), normalize(output))
    reference_words = len(alignment.references[0])
    ending_omissions = sum(
        chunk.ref_end_idx - chunk.ref_start_idx
        for chunk in alignment.alignments[0]
        if chunk.type == "delete" and chunk.ref_end_idx == reference_words
    )
    return [
        {
            "name": "word_error_rate",
            "score": alignment.wer,
            "explanation": (
                f"{alignment.substitutions} substitutions, {alignment.deletions} deletions, "
                f"{alignment.insertions} insertions across {reference_words} reference words"
            ),
        },
        {"name": "ending_word_omissions", "score": ending_omissions},
    ]


def require_mapping(value, field):
    if not isinstance(value, dict) or not value or any(not key.strip() for key in value):
        raise ValueError(f"{field} must be a non-empty object with non-blank keys.")
    return value


def read_transcript(directory, path):
    if not isinstance(path, str) or not path.strip():
        raise ValueError("Every transcript path must be a non-blank string.")
    return (directory / path).read_text(encoding="utf-8-sig")


def load_manifest(path):
    manifest = require_mapping(json.loads(path.read_text(encoding="utf-8-sig")), "The manifest")
    name = manifest.get("dataset")
    if not isinstance(name, str) or not name.strip():
        raise ValueError("dataset must be a non-blank name.")

    references = {}
    for clip, source in require_mapping(manifest.get("references"), "references").items():
        reference = read_transcript(path.parent, source)
        if not normalize(reference):
            raise ValueError(f"Reference for {clip!r} has no words to score.")
        references[clip] = reference

    runs = {}
    for run, outputs in require_mapping(manifest.get("runs"), "runs").items():
        require_mapping(outputs, f"Run {run!r}")
        if outputs.keys() != references.keys():
            raise ValueError(f"Run {run!r} must include exactly the clips in references.")
        runs[run] = {clip: read_transcript(path.parent, source) for clip, source in outputs.items()}
    return name, references, runs


def get_dataset(client, name, references):
    reference_data = json.dumps(references, sort_keys=True, ensure_ascii=False).encode("utf-8")
    name = f"{name}-{hashlib.sha256(reference_data).hexdigest()[:12]}"
    matches = [dataset["id"] for dataset in client.datasets.list() if dataset["name"] == name]
    if not matches:
        return client.datasets.create_dataset(
            name=name,
            examples=[
                {"input": {"clip": clip}, "output": {"reference": text}}
                for clip, text in references.items()
            ],
        )
    if len(matches) > 1:
        raise ValueError(f"Phoenix has multiple datasets named {name!r}. Choose a unique name.")

    dataset = client.datasets.get_dataset(dataset={"id": matches[0]})
    saved = {example["input"].get("clip"): example["output"].get("reference") for example in dataset}
    if len(dataset) != len(references) or saved != references:
        raise ValueError(f"References differ from the Phoenix dataset {name!r}. Choose a new dataset name.")
    return dataset


def run_evaluations(client, name, references, runs):
    dataset = get_dataset(client, name, references)
    url = client.experiments.get_dataset_experiments_url(dataset.id)
    print(f"Compare experiments at {url}", flush=True)

    # Explicit API writes keep replay on the loopback client used for datasets.
    for run, transcripts in runs.items():
        experiment = client.experiments.create(
            dataset_id=dataset.id,
            dataset_version_id=dataset.version_id,
            experiment_name=run,
        )
        for example in dataset:
            start = datetime.now(UTC)
            transcript = transcripts[example["input"]["clip"]]
            saved = client.experiments.log_run(
                experiment_id=experiment["id"],
                dataset_example_id=example["node_id"],
                output=transcript,
                start_time=start,
                end_time=datetime.now(UTC),
            )
            for score in transcript_quality(transcript, example["output"]):
                client.experiments.log_evaluation(experiment_run_id=saved["id"], **score)
        print(f"Saved {run!r} with {len(references)} scored clips.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path, help="JSON file describing references and saved runs")
    parser.add_argument("--port", type=int, default=6006, help="Local Phoenix port (default: 6006)")
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535.")
    endpoint = f"http://127.0.0.1:{args.port}"
    try:
        name, references, runs = load_manifest(args.manifest)
        with httpx.Client(base_url=endpoint, trust_env=False) as http_client:
            run_evaluations(Client(http_client=http_client), name, references, runs)
    except httpx.ConnectError:
        parser.error(f"Could not connect to Phoenix at {endpoint}. Start the local server first.")
    except (OSError, ValueError, httpx.HTTPError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()

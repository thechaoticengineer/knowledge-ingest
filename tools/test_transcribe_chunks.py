from io import BytesIO
import os
import shutil
import subprocess
import unittest
from decimal import Decimal
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
from urllib.error import HTTPError

from transcribe_chunks import (
    MissingJobError, api_origin, chunk_ranges, split, status, submit,
    transcribe_local, transcribe_part, trim_duplicate_prefix,
)


class TranscribeChunksTests(unittest.TestCase):
    def test_ranges_start_every_twenty_minutes_with_ten_seconds_of_overlap(self):
        self.assertEqual(list(chunk_ranges(Decimal('2415.5'))), [(0, 1210), (1200, 2410), (2400, Decimal('2415.5'))])
        self.assertEqual(list(chunk_ranges(Decimal(1210))), [(0, 1210)])

    @unittest.skipUnless(shutil.which('ffmpeg') and shutil.which('ffprobe'), 'FFmpeg and FFprobe are required')
    def test_split_keeps_all_samples_from_a_delayed_audio_track(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            video = root / 'delayed.mp4'
            subprocess.run([
                'ffmpeg', '-nostdin', '-v', 'error',
                '-f', 'lavfi', '-i', 'color=size=16x16:rate=5:duration=4',
                '-itsoffset', '1.5', '-f', 'lavfi', '-i', 'sine=sample_rate=16000:duration=2',
                '-c:v', 'mpeg4', '-c:a', 'alac', str(video),
            ], check=True)
            audio_start = subprocess.check_output([
                'ffprobe', '-v', 'error', '-select_streams', 'a:0', '-show_entries',
                'stream=start_time', '-of', 'csv=p=0', str(video),
            ], text=True).strip()
            self.assertGreater(Decimal(audio_start), 1)

            parts = root / 'parts'
            with patch('builtins.print'):
                split(video, parts)
            self.assertEqual(sorted(p.name for p in parts.iterdir()), ['part-0001.flac', 'parts.json'])
            checksums = [subprocess.check_output([
                'ffmpeg', '-nostdin', '-v', 'error', '-i', str(path), '-map', '0:a:0', '-f', 'md5', '-',
            ]) for path in (video, parts / 'part-0001.flac')]
            self.assertEqual(checksums[0], checksums[1])

    def test_submit_sends_output_limit_with_the_audio(self):
        def verify_upload(method, path, *, body, headers):
            payload = b''.join(body)
            self.assertEqual((method, path), ('POST', '/transcriptions'))
            self.assertEqual(int(headers['Content-Length']), len(payload))
            self.assertIn(b'name="maxOutputTokens"\r\n\r\n10000\r\n', payload)
            self.assertIn(b'Content-Type: audio/flac\r\n\r\naudio bytes\r\n', payload)

        with TemporaryDirectory() as directory, patch('transcribe_chunks.http.client.HTTPConnection') as connect:
            part = Path(directory) / 'part-0001.flac'
            part.write_bytes(b'audio bytes')
            connection = connect.return_value
            connection.request.side_effect = verify_upload
            response = connection.getresponse.return_value.__enter__.return_value
            response.status = 202
            response.read.return_value = b'{"status":"processing"}'

            self.assertEqual(submit(part, api_origin('http://127.0.0.1:8080')), {'status': 'processing'})
            connection.request.assert_called_once()

    def test_status_distinguishes_a_missing_job_from_an_unrelated_404(self):
        api = api_origin('http://127.0.0.1:8080')
        for code, exception in (
            ('transcription_not_found', MissingJobError),
            ('gemini_job_not_found', MissingJobError),
            ('unrelated', ValueError),
        ):
            with self.subTest(code=code), patch('transcribe_chunks.build_opener') as opener:
                body = BytesIO(f'{{"errorCode":"{code}","error":"Not found."}}'.encode())
                opener.return_value.open.side_effect = HTTPError('', 404, 'Not found', {}, body)
                with self.assertRaises(exception) as error:
                    status(api, 'a' * 32)
                self.assertIs(type(error.exception), exception)

    def test_invalid_status_does_not_replace_a_saved_job(self):
        api = api_origin('http://127.0.0.1:8080')
        with (
            TemporaryDirectory() as directory,
            patch('transcribe_chunks.build_opener') as opener,
            patch('transcribe_chunks.submit') as post,
        ):
            part = Path(directory) / 'part-0001.flac'
            receipt = part.with_suffix('.job')
            receipt.write_text('a' * 32)
            for retry_failed in (False, True):
                with self.subTest(retry_failed=retry_failed):
                    opener.return_value.open.return_value = BytesIO(b'null')
                    with self.assertRaisesRegex(ValueError, 'invalid job status'):
                        transcribe_part(part, api, retry_failed=retry_failed)
                    post.assert_not_called()
                    self.assertEqual(receipt.read_text(), 'a' * 32)

    def test_saved_failed_or_missing_parts_require_explicit_retry(self):
        api = api_origin('http://127.0.0.1:8080')
        for saved in ({'status': 'failed'}, {'status': 'cancelled'}, MissingJobError('Missing.')):
            with self.subTest(saved=saved), TemporaryDirectory() as directory:
                part = Path(directory) / 'part-0001.flac'
                receipt = part.with_suffix('.job')
                receipt.write_text('a' * 32)
                replacement = {'id': 'b' * 32, 'status': 'completed', 'transcript': {'text': 'New transcript'}}
                with (
                    patch('transcribe_chunks.status') as get_status,
                    patch('transcribe_chunks.submit', return_value=replacement) as post,
                ):
                    if isinstance(saved, Exception):
                        get_status.side_effect = saved
                    else:
                        get_status.return_value = saved
                    with self.assertRaises(ValueError):
                        transcribe_part(part, api)
                    post.assert_not_called()
                    self.assertEqual(receipt.read_text(), 'a' * 32)

                    transcribe_part(part, api, retry_failed=True)
                    post.assert_called_once_with(part, api)
                    self.assertEqual(receipt.read_text().strip(), 'b' * 32)
                    self.assertEqual(part.with_suffix('.txt').read_text(), 'New transcript')
                    transcribe_part(part, api, retry_failed=True)
                    post.assert_called_once()

    def test_failed_resubmission_keeps_the_saved_job(self):
        api = api_origin('http://127.0.0.1:8080')
        with (
            TemporaryDirectory() as directory,
            patch('transcribe_chunks.status', return_value={'status': 'failed'}),
            patch('transcribe_chunks.submit', side_effect=ValueError('Upload failed.')),
        ):
            part = Path(directory) / 'part-0001.flac'
            receipt = part.with_suffix('.job')
            receipt.write_text('a' * 32)
            with self.assertRaisesRegex(ValueError, 'Upload failed'):
                transcribe_part(part, api, retry_failed=True)
            self.assertEqual(receipt.read_text(), 'a' * 32)

    def test_local_transcription_ignores_remote_settings_and_saves_only_speech(self):
        def run(command, **options):
            if command[0] == 'ffmpeg':
                return subprocess.CompletedProcess(command, 0)
            self.assertIn('--whisper-mode', command)
            self.assertEqual(command[command.index('--whisper-mode') + 1], 'local')
            self.assertNotIn('VOXTYPE_WHISPER_MODE', options['env'])
            config = Path(command[command.index('--config') + 1]).read_text()
            self.assertIn('model = "base"', config)
            return subprocess.CompletedProcess(command, 0, stdout=(
                'Loading audio file: "audio.wav"\nAudio format: 16000 Hz\nProcessing samples...\n\n'
                'Pierwszy akapit.\n\nDrugi akapit.\n'
            ))

        with TemporaryDirectory() as directory:
            output = Path(directory) / 'transcript.txt'
            with (
                patch.dict(os.environ, {'VOXTYPE_WHISPER_MODE': 'remote'}),
                patch('transcribe_chunks.shutil.which', return_value='/usr/bin/voxtype'),
                patch('transcribe_chunks.subprocess.run', side_effect=run),
                patch('builtins.print'),
            ):
                transcribe_local(Path('recording.mp4'), output, 'base', 'pl', None)
            self.assertEqual(output.read_text(), 'Pierwszy akapit.\n\nDrugi akapit.\n')

    def test_exact_join_discards_only_the_repeated_prefix(self):
        previous = 'Początek. Potem pada kilka ważnych słów.'
        following = 'potem pada kilka ważnych słów. I jeszcze jedna uwaga.'
        self.assertEqual(trim_duplicate_prefix(previous, following), ('I jeszcze jedna uwaga.', 5))

    def test_join_keeps_opening_punctuation_on_the_new_text(self):
        for addition in (
            '[inaudible] Then silence.', '(One more note.)', '"A quote."', '« A quote. »',
            '¿Cómo estás?', '¡Claro que sí!', '— Take a seat.', '”Se upp!”',
            '— “That’s true.”', '<inaudible> Then silence.', '…and then silence.', '...and then silence.',
            '"...and then silence."', '[ ... and then silence.]',
            '[…] Then silence.', '[?! unclear] Then silence.', '— $20, she said.',
            '”—Se upp!”', '.5 is half a unit.',
            '... and then silence.', '… and then silence.',
            '+5 is fine.', '≈5 will do.', '**Important** notes follow.',
            '".NET" is the framework.', '“!Help” is the command.',
            '.NET is the framework.', '#1 was selected.', '@alice mentioned it.',
        ):
            with self.subTest(addition=addition):
                previous = 'The same four words.'
                following = 'The same four words. ' + addition
                self.assertEqual(trim_duplicate_prefix(previous, following), (addition, 4))

    def test_join_removes_closing_quotes_from_the_repeated_text(self):
        for repeated in ('"The same four words"', '"The same four words."', '« The same four words. »',
                         '«The same four words».', '“The same four words—”', '“The same four words —”',
                         '"The same four words — "', '« The same four words —\u202f»'):
            with self.subTest(repeated=repeated):
                new_text = 'And here is new text.'
                following = repeated + ' ' + new_text
                self.assertEqual(trim_duplicate_prefix('The same four words.', following), (new_text, 4))

        for repeated in ('“The same four words”', '"The same four words"', '« The same four words.\u202f»'):
            with self.subTest(repeated=repeated):
                new_text = '—she paused.'
                self.assertEqual(trim_duplicate_prefix('The same four words.', repeated + new_text), (new_text, 4))

        nested_quotes = '“Those were ‘the same four words’” and she left.'
        self.assertEqual(trim_duplicate_prefix('She said those were the same four words.', nested_quotes),
                         ('and she left.', 6))
        following = '“The same four words”[inaudible] Then silence.'
        self.assertEqual(trim_duplicate_prefix('The same four words.', following), ('[inaudible] Then silence.', 4))

        following = '« Les quatre mêmes mots\u202f»[inaudible] Puis elle part.'
        self.assertEqual(trim_duplicate_prefix('Les quatre mêmes mots.', following), ('[inaudible] Puis elle part.', 4))
        following = '‘We can’t do that now’[inaudible] Then she left.'
        self.assertEqual(trim_duplicate_prefix('We can’t do that now.', following), ('[inaudible] Then she left.', 5))
        following = '„To te same słowa”[inaudible] Potem cisza.'
        self.assertEqual(trim_duplicate_prefix('To te same słowa.', following), ('[inaudible] Potem cisza.', 4))

    def test_join_discards_sentence_end_ellipses_from_the_repeated_text(self):
        for end in ('…', '...'):
            with self.subTest(end=end):
                previous = 'The same four words' + end
                new_text = 'And here is new text.'
                self.assertEqual(trim_duplicate_prefix(previous, previous + ' ' + new_text), (new_text, 4))

    def test_join_discards_repeated_dash_but_keeps_new_dialogue(self):
        previous = 'The same four words —'
        new_text = 'and here are new words.'
        self.assertEqual(trim_duplicate_prefix(previous, previous + ' ' + new_text), (new_text, 4))
        following = 'The same four words\n— Take a seat.'
        self.assertEqual(trim_duplicate_prefix(previous, following), ('— Take a seat.', 4))

    def test_join_discards_currency_suffix_from_a_repeated_amount(self):
        previous = 'The cost was €20.'
        for spacing in ('', ' ', '\u00a0', '\u202f'):
            with self.subTest(spacing=spacing):
                following = f'The cost was 20{spacing}€ and that was it.'
                self.assertEqual(trim_duplicate_prefix(previous, following), ('and that was it.', 4))
        following = 'The cost was 20. €25 with a tip.'
        self.assertEqual(trim_duplicate_prefix(previous, following), ('€25 with a tip.', 4))

    def test_join_discards_closing_formatting_from_the_repeated_text(self):
        previous = 'The same four words.'
        new_text = 'Here is new text.'
        for repeated in ('The same **four words**.', 'The same `four words`.'):
            with self.subTest(repeated=repeated):
                self.assertEqual(trim_duplicate_prefix(previous, repeated + ' ' + new_text), (new_text, 4))

    def test_ai_can_match_a_variation_without_rewriting_the_remainder(self):
        previous = 'Przedtem pada kilka ważnych słów.'
        following = 'Potem pada kilka ważnych słów. To jest nowy tekst.'
        self.assertEqual(trim_duplicate_prefix(previous, following, lambda _, __, count: count == 5),
                         ('To jest nowy tekst.', 5))
        self.assertEqual(trim_duplicate_prefix(previous, following, lambda *_: False), (following, 0))

    def test_ai_receives_only_the_end_and_beginning(self):
        def choose(left, right, count):
            self.assertEqual(left, ['ending'] * 75 + ['przedtem', 'pada', 'kilka', 'ważnych', 'słów'])
            self.assertEqual(right, ['potem', 'pada', 'kilka', 'ważnych', 'słów'] + ['beginning'] * 75)
            self.assertEqual(count, 5)
            return False

        previous = 'earlier words ' * 100 + 'ending ' * 75 + 'Przedtem pada kilka ważnych słów.'
        following = 'Potem pada kilka ważnych słów. ' + 'beginning ' * 75 + 'later words ' * 100
        self.assertEqual(trim_duplicate_prefix(previous, following, choose), (following, 0))


if __name__ == '__main__':
    unittest.main()

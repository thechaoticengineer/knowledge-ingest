import unittest
from decimal import Decimal
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from transcribe_chunks import api_origin, chunk_ranges, submit, trim_duplicate_prefix


class TranscribeChunksTests(unittest.TestCase):
    def test_ranges_start_every_twenty_minutes_with_ten_seconds_of_overlap(self):
        self.assertEqual(list(chunk_ranges(Decimal('2415.5'))), [(0, 1210), (1200, 2410), (2400, Decimal('2415.5'))])
        self.assertEqual(list(chunk_ranges(Decimal(1210))), [(0, 1210)])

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

    def test_exact_join_discards_only_the_repeated_prefix(self):
        previous = 'Początek. Potem pada kilka ważnych słów.'
        following = 'potem pada kilka ważnych słów. I jeszcze jedna uwaga.'
        self.assertEqual(trim_duplicate_prefix(previous, following), ('I jeszcze jedna uwaga.', 5))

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

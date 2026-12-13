import unittest
from decimal import Decimal

from transcribe_chunks import chunk_ranges, trim_duplicate_prefix


class TranscribeChunksTests(unittest.TestCase):
    def test_ranges_start_every_twenty_minutes_with_ten_seconds_of_overlap(self):
        self.assertEqual(list(chunk_ranges(Decimal('2415.5'))), [(0, 1210), (1200, 2410), (2400, Decimal('2415.5'))])
        self.assertEqual(list(chunk_ranges(Decimal(1210))), [(0, 1210)])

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

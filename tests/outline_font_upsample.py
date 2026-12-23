"""Prevent the bitmap glyph resampler from rebuilding X weights per row."""
from pathlib import Path
import re
import unittest


class OutlineFontUpsample(unittest.TestCase):
    def test_column_taps_are_prepared_before_the_output_rows(self):
        source = (Path(__file__).resolve().parents[1] /
                  'src/render/outline_font.cpp').read_text(encoding='utf-8')
        body = source.split('void Upsample(', 1)[1].split('\n}\n', 1)[0]
        before_rows, rows = body.split('for (int y = 0;', 1)
        # Both axes keep the same Catmull-Rom weights. The X-axis call must
        # run outside the rows loop, leaving only the Y-axis call inside.
        self.assertEqual(len(re.findall(r'\bCubicWeights\(', before_rows)), 1)
        self.assertEqual(len(re.findall(r'\bCubicWeights\(', rows)), 1)


if __name__ == '__main__':
    unittest.main()

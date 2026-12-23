#!/usr/bin/env python3
"""strip_inventory.py mirrors StripVolume::FitQuad and BrushRelief::AwayFromRoadClear
(the same cases as tests/strip_volume.cpp), so its offline coverage counts match the runtime."""
import importlib.util, unittest
from pathlib import Path
_spec = importlib.util.spec_from_file_location('strip_inventory', Path(__file__).with_name('strip_inventory.py'))
inv = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(inv)


def card(*corners):
    return [(p, (float(k & 1), float(k >> 1))) for k, p in enumerate(corners)]


def side(quad, route):
    reason, fit = inv.fit_quad(quad)
    if reason: return reason
    n, qa, qb = fit
    away, why = inv.away_clear(qa, qb, n, inv.Route(route))
    return (why, tuple(round(a, 3) for a in away)) if away else 'flat: ' + why


ROAD = [(-50, -10), (0, -10), (50, -10)]
PLAIN = card((0, 4, 0), (8, 4, 0), (0, 0, 0), (8, 0, 0))


class StripInventory(unittest.TestCase):
    def test_side_tiers(self):
        self.assertEqual(side(PLAIN, ROAD), ('strict', (0.0, 0.0, 1.0)))
        self.assertEqual(side(PLAIN, [(-50, 10), (50, 10)]), ('strict', (0.0, 0.0, -1.0)))
        self.assertEqual(side(PLAIN, [(-50, -100), (50, -100)]), ('wide', (0.0, 0.0, 1.0)))
        self.assertEqual(side(PLAIN, [(-50, -500), (50, -500)])[0], 'clear')
        self.assertEqual(side(PLAIN, [(20, -60), (20, 60)])[0], 'clear')   # side-on: along the road
        self.assertEqual(side(PLAIN, [(-50, -6), (50, -6), (50, 7), (-50, 7)]), 'flat: roads close on both sides')
        self.assertEqual(side(PLAIN, [(-50, 0), (50, 0)]), 'flat: route in the card plane')

    def test_shapes(self):
        self.assertEqual(side(card((0, 4, 0), (8, 4, 0), (0, 0, 0), (8, -1.5, 0)), ROAD)[0], 'strict')     # trapezoid
        self.assertEqual(side(card((0, 4, 0), (8, 4, 0), (0, 0, .6), (8, 0, -.6)), ROAD)[0], 'strict')     # bent a little
        self.assertEqual(side(card((0, 10, 0), (8, 10, 0), (0, 0, 0), (8, 0, 3)), ROAD), "folded")
        self.assertEqual(side(card((0, 4, 0), (8, 4, 0), (0, 0, 0), (12, 1, 0)), ROAD), 'not vertical')
        self.assertEqual(side(card((0, 1, 0), (8, 1, 0), (0, 0, 0), (8, 0, 0)), ROAD)[0], 'strict')       # 1-unit hedge
        self.assertEqual(side(card((0, .5, 0), (8, .5, 0), (0, 0, 0), (8, 0, 0)), ROAD), 'short')
        cropped = [(p, (uv[0] * .5, uv[1])) for p, uv in PLAIN]
        self.assertEqual(side(cropped, ROAD), 'cropped uv')

    def test_stage_codes(self):
        self.assertTrue(inv.STAGE.match('uk01hi.bfl') and inv.STAGE.match('swe11lo.bfl'))
        self.assertFalse(inv.STAGE.match('ukhit.bfl'))


if __name__ == '__main__':
    unittest.main()

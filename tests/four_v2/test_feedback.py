"""Opt-in Rack-linked checks for effective inputs of the sine PM benchmarks."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import build


class FeedbackWorkloads(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.path = Path(tmp.name)
        cls.capture = build.build(build.HERE/'bench.cpp', build.ROOT, 'capture', cls.path/'capture')
        cls.env = os.environ.copy()
        cls.env['DYLD_LIBRARY_PATH' if sys.platform=='darwin' else 'LD_LIBRARY_PATH'] = str(
            Path(os.environ.get('RACK_DIR', build.ROOT/'Rack-SDK')).resolve())

    def stream(self, case, period):
        cmd = [self.capture, '--case', case, '--voices', '4', '--rate', '48000', '--capture']
        result = subprocess.run(cmd, cwd=self.path, env=self.env)
        self.assertEqual(result.returncode, 0, case)
        # Same-build ReplayInput: algorithm, 27 floats, two int[4] arrays, external PM.
        rows = list(struct.iter_unpack('=i27f8if', (self.path/'inputs.bin').read_bytes()))
        self.assertEqual(len(rows), 4*period)
        for row in rows:
            self.assertTrue(all(x > 0 for x in row[12:16]), case)
            self.assertEqual(row[16:24], (0.,)*8, case)
        return rows

    def test_static_feedback_masks_and_algorithms(self):
        for case, mask, algorithm in [('S0', 0, 1), ('S1', 8, 1), ('SC', 1, 1), ('S2', 10, 1),
                                      ('S4', 15, 1), ('SM', 15, 1), ('SP', 0, 7), ('SF', 0, 10)]:
            with self.subTest(case=case):
                for row in self.stream(case, 1):
                    self.assertEqual(row[0]+1, algorithm)
                    self.assertEqual(row[4:8], (5, 6, 7, 8))
                    self.assertEqual(row[28:32], (0, 1, 0, 1) if case=='SM' else (0,)*4)
                    for i, feedback in enumerate(row[24:28]):
                        self.assertAlmostEqual(feedback, .35 if mask & (1<<i) else 0.)

    def test_sine_grid(self):
        from measure import SINE_GRID
        self.assertEqual(len(SINE_GRID), 11)
        self.assertEqual({case for case, _ in SINE_GRID}, set('S0 S1 SC S2 S4 SM SP SF SA SL SX'.split()))
        for case, widths in SINE_GRID:
            self.assertEqual(widths, (1, 4, 8, 16) if case in ('S0', 'S1', 'S2') else (1, 16))

    def test_modulation_crosses_zero_only_in_switching_case(self):
        for case in ('SA', 'SL', 'SX'):
            with self.subTest(case=case):
                rows = self.stream(case, 256)
                for lane in range(4):
                    for i in (1, 12, 13, 14, 15, 24, 25, 26, 27, 36):
                        values = [row[i] for row in rows[lane::4]]
                        self.assertGreater(len(set(values)), 16)
                        if 24 <= i < 28:
                            self.assertEqual(values.count(0.), 128 if case=='SX' else 0)
                            # The same bipolar input reaches a different maximum
                            # after Legacy normalization than after Additive CV.
                            peak = {'SA': .53, 'SL': .624, 'SX': .18}[case]
                            self.assertAlmostEqual(max(values), peak, delta=.001)


if __name__ == '__main__':
    unittest.main()

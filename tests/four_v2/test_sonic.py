import json
import struct
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from sonic import compare


class Sonic(unittest.TestCase):
    def test_coverage(self):
        from sonic import cases
        for layer in ('engine','module'):
            rows = list(cases(layer))
            self.assertEqual({abs(i) for i, _, _ in rows if abs(i)<=16}, set(range(1,17)))
            self.assertEqual({r for _, r, _ in rows}, {44100,48000,96000})
            self.assertEqual({v for _, _, v in rows}, {1,4,8,16})
            if layer == 'module':
                self.assertEqual({i for i, _, _ in rows}, set(range(-18,19))-{0})

    def test_history(self):
        from sonic import drift
        self.assertEqual(drift({'x': {'sha256':'a'}}, {'x': {'sha256':'b'}}), ['x'])

    def test_supplemental_history(self):
        from sonic import reference_drift
        with TemporaryDirectory() as tmp:
            evidence = Path(tmp)
            (evidence/'feedback').mkdir()
            stored = dict(original='pin', transition_driver='source', pm_edges='bits',
                          transitions={'engine': 'state', 'module-Additive': 'audio'})
            (evidence/'feedback/sonic.json').write_text(json.dumps(stored))
            engine = dict(stored, transitions={'engine': 'state'})
            self.assertEqual(reference_drift(engine, evidence), [])
            for key in ('original', 'transition_driver', 'pm_edges'):
                self.assertEqual(reference_drift(dict(engine, **{key: 'changed'}), evidence), [key])
            module = dict(original='pin', transition_driver='source', transitions={'module-Additive': 'changed'})
            self.assertEqual(reference_drift(module, evidence), ['module-Additive'])

    def test_missing_pin(self):
        from build import extract
        with TemporaryDirectory() as tmp, self.assertRaises(RuntimeError):
            extract('0'*40, Path(tmp))

    def test_foreign_header(self):
        from build import check_deps
        with self.assertRaises(RuntimeError):
            check_deps(Path('original'), [Path('candidate/src/FourV2/engine.h')])

    def test_bits(self):
        z = bytes(8)
        self.assertEqual(compare(z, z, 1, 2)['different'], 0)
        for bit in (1, 0x80000000):
            r = compare(z, struct.pack('<II', 0, bit), 1, 2)
            self.assertEqual((r['different'], r['first']), (1, (0, 1)))
        for bad in (z[:-1], z+b'0', struct.pack('<ff', 0, float('nan')),
                    struct.pack('<ff', float('inf'), 0)):
            with self.assertRaises(ValueError):
                compare(z, bad, 1, 2)


if __name__ == '__main__':
    unittest.main()

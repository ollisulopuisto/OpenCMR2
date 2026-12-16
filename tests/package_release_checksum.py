"""Verify that archive checksums do not require a whole-file read."""
from contextlib import redirect_stdout
import hashlib
import io
from pathlib import Path
import random
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import package_release


class ReleaseChecksumTests(unittest.TestCase):
    def test_archive_digest_matches_for_zip_and_tar_without_whole_file_read(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            binary = root / 'opencmr2'
            binary.write_bytes(random.Random(16).randbytes(2 * 1024 * 1024 + 31))
            for extension in ('.zip', '.tar.gz'):
                with self.subTest(extension=extension):
                    archive = root / f'release{extension}'
                    with patch.object(sys, 'argv', ['package_release.py', '--binary',
                                                    str(binary), '--output', str(archive)]), \
                         patch.object(Path, 'read_bytes', side_effect=AssertionError('whole-file checksum read')), \
                         redirect_stdout(io.StringIO()):
                        package_release.main()
                    self.assertGreater(archive.stat().st_size, 2 * 1024 * 1024)
                    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
                    self.assertEqual(archive.with_name(archive.name + '.sha256').read_text(),
                                     f'{digest}  {archive.name}\n')


if __name__ == '__main__':
    unittest.main()

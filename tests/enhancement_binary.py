"""Run actual binary entry/platform/helper dispatch in an isolated synthetic release."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

BINARY = Path(sys.argv.pop(1)).resolve()
OVERLAY = len(sys.argv)>1 and sys.argv[1]=='overlay'
if OVERLAY: sys.argv.pop(1)


class BinaryTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='cmr cli spaces ')
        self.root = Path(self.tmp.name)
        self.exe = self.root / BINARY.name
        shutil.copy2(BINARY, self.exe)
        # Build rpath uses adjacent SDL; preserve that source's existing dependencies.
        for lib in BINARY.parent.glob('*SDL*'):
            if lib.is_file():
                shutil.copy2(lib, self.root / lib.name)
        self.tools = self.root / 'enhancements/scenery-patch'
        self.tools.mkdir(parents=True)
        self.game = self.root / 'owned data'
        self.profile = self.root / 'profile'
        self.profile.mkdir()
        (self.profile / 'opencmr2.ini').write_text('[video]\ndriver_name_overrides=0\n')
        (self.profile / 'progress.pps').write_bytes(b'valuable profile')
        (self.profile / 'Configuration').mkdir()
        (self.profile / 'Configuration/Controller.rcf').write_bytes(b'saved controls sentinel')
        (self.profile / 'pps').mkdir()
        (self.profile / 'pps/progress.pps').write_bytes(b'valuable profile')
        for file in ['Game/Bigfiles/common.bfl', 'FrontEnd/common.bfl', 'Sounds/surface.bfl', 'CountrySpecific/Europe/englishtext.bfl', 'SetupRep/640/common.bfl']:
            path = self.game / file
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'original')
        self.env = dict(os.environ, SDL_VIDEODRIVER='dummy', OPENCMR2_HEADLESS='1')
        self.env.pop('OPENCMR2_DATA', None)

    def tearDown(self):
        self.assertEqual((self.profile / 'Configuration/Controller.rcf').read_bytes(), b'saved controls sentinel')
        self.assertEqual((self.profile / 'progress.pps').read_bytes(), b'valuable profile')
        self.assertEqual((self.profile / 'opencmr2.ini').read_text(), '[video]\ndriver_name_overrides=0\n')
        self.tmp.cleanup()

    def run_binary(self, *args):
        return subprocess.run([str(self.exe), '--data', str(self.game), '--user-dir', str(self.profile), '--prepare-only', *args], env=self.env, capture_output=True, text=True, timeout=30)

    def helper(self, fail=False):
        (self.tools / 'prepare.py').write_text('''import argparse
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--input-dir');p.add_argument('--cache-dir');p.add_argument('--mode');p.add_argument('--cars');p.add_argument('--mods-dir');p.add_argument('--all-trees',action='store_true');a=p.parse_args()
''' + ("raise SystemExit(7)\n" if fail else '''root=Path(a.cache_dir);out=root/('cars-test' if a.cars else 'scenery-test');out.mkdir(parents=True,exist_ok=True)
(out/'manifest.tsv').write_text('synthetic')
(out/'sub.cin').write_text('replacement car')
(out/'car-names.tsv').write_bytes(('OPENCMR2-CAR-NAMES-1'+chr(10)+'sub'+chr(9)+'Subaru Impreza 555 Spain 1996'+chr(9)+'Impreza 555 Spain 1996'+chr(10)).encode())
print(('OPENCMR2_CARS=' if a.cars else 'OPENCMR2_PACK=')+str(out))
'''))

    @unittest.skipIf(OVERLAY, 'main entry covered by binary tests')
    def test_controls_help_and_invalid_bindings(self):
        r = subprocess.run([str(self.exe), '--help-controls'], capture_output=True, text=True, env=self.env)
        self.assertEqual(r.returncode, 0)
        self.assertIn('--bind-key', r.stdout)
        self.assertFalse((self.profile / 'opencmr2.log').exists())
        for values in [('--bind-key', 'left=Escape'), ('--bind-key', 'left=A', '--bind-key', 'right=A'), ('--bind-key',)]:
            r = self.run_binary(*values)
            self.assertNotEqual(r.returncode, 0)
        self.assertFalse((self.profile / 'opencmr2.log').exists())
        r = self.run_binary('--bind-key', 'left=A', '--bind-key', '2:brake=Keypad 2')
        self.assertEqual(r.returncode, 0, r.stderr)

    @unittest.skipIf(OVERLAY, 'main entry covered by binary tests')
    def test_missing_car_folder_before_scenery_preparation(self):
        self.helper(fail=True)
        r = self.run_binary('--trees', 'shell', '--cars', '205-finland-1986')
        self.assertNotEqual(r.returncode, 0)
        self.assertIn('--mods-dir', r.stderr)
        self.assertNotIn('helper exited', r.stderr)
        self.assertFalse((self.profile / 'enhancements').exists())

    @unittest.skipIf(OVERLAY, 'main entry covered by binary tests')
    def test_help_no_profile(self):
        r = subprocess.run([str(self.exe), '--help'], capture_output=True, text=True, env=self.env)
        self.assertEqual(r.returncode, 0)
        self.assertIn('--cars LIST', r.stdout)
        self.assertIn('--car-names skin|original', r.stdout)
        self.assertIn('--trees original|shell|crossed', r.stdout)
        self.assertFalse((self.profile / 'opencmr2.log').exists())

    @unittest.skipIf(OVERLAY, "main entry covered by binary tests")
    def test_dispatch_repeat_and_no_shell_expansion(self):
        self.helper()
        for _ in range(2):
            r = self.run_binary('--trees', 'crossed', '--spectators', 'animated', '--driver-names', 'real')
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn('scenery-test', r.stdout)
        r = self.run_binary('--cars', 'one', '--mods-dir', 'not a shell; $(touch bad)')
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertFalse((self.root / 'bad').exists())

    @unittest.skipIf(OVERLAY, "main entry covered by binary tests")
    def test_failure_no_launch(self):
        self.helper(fail=True)
        r = self.run_binary('--trees', 'shell')
        self.assertNotEqual(r.returncode, 0)
        self.assertIn('exited 7', r.stderr)

    @unittest.skipIf(OVERLAY, "main entry covered by binary tests")
    def test_invalid_and_conflicting_args(self):
        for args in [('--car-names', 'invalid'), ('--trees', 'invalid'), ('--cars', 'one'), ('--trees', 'shell', '--scenery-dir', str(self.root))]:
            self.assertNotEqual(self.run_binary(*args).returncode, 0)

    @unittest.skipIf(OVERLAY, 'full game entry only')
    def test_user_combined_equals_textures_dispatch(self):
        self.helper()
        for name, marker, manifest in [('france1_prepare.py','OPENCMR2_TEXTURES=','france1-textures.tsv'), ('road_prepare.py','OPENCMR2_ROADS=','road-pair.tsv'), ('finland1_roads.py','OPENCMR2_ROADS=','road-pair.tsv'), ('uprez_prepare.py','OPENCMR2_TEXTURES=','uprez-textures.tsv')]:
            (self.tools/name).write_text("""import argparse
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--input-dir');p.add_argument('--cache-dir');a=p.parse_args()
out=Path(a.cache_dir)/'"""+name+"""';out.mkdir(parents=True,exist_ok=True)
(out/'"""+manifest+"""').write_text('synthetic')
print('"""+marker+"""'+str(out))
""")
        r=self.run_binary('--trees','shell','--spectators','animated','--driver-names','real',
                          '--cars','205-finland-1986,subaru-spain-1996,fabia-redbull,lancer-finland-2001',
                          '--mods-dir','mods','--tree-wind','on','--roads','curved','--textures=france1')
        self.assertEqual(r.returncode,0,r.stderr+r.stdout)
        for marker in ['OPENCMR2_TEXTURES=','OPENCMR2_ROADS=','OPENCMR2_PACK=','OPENCMR2_CARS=']:
            self.assertIn(marker,r.stdout)
        r=self.run_binary('--asset-upgrades');self.assertEqual(r.returncode,0,r.stderr+r.stdout)
        for marker in ['OPENCMR2_TEXTURES=','OPENCMR2_PACK=']:self.assertIn(marker,r.stdout)
        # Rounded roads are made at load from each stage's own model: no road pack.
        self.assertNotIn('OPENCMR2_ROADS=',r.stdout)
        # The folder for an iPad or phone holds both packs and the options they need; the game is not started.
        out=self.root/'for the ipad';out.mkdir()
        r=subprocess.run([str(self.exe),'--data',str(self.game),'--user-dir',str(self.profile),'--asset-upgrades','--export-packs',str(out)],env=self.env,capture_output=True,text=True,timeout=30)
        self.assertEqual(r.returncode,0,r.stderr+r.stdout)
        self.assertEqual({p.relative_to(out).as_posix() for p in out.rglob('*') if p.is_file()},
                         {'Packs/packs.tsv','Packs/scenery/manifest.tsv','Packs/scenery/car-names.tsv','Packs/textures/uprez-textures.tsv'})
        listed=(out/'Packs/packs.tsv').read_text()
        for line in ['option\tvideo.tree_wind\t1\n','option\tvideo.texture_uprez\t1\n']:self.assertIn(line,listed)
        r=self.run_binary('--packs-dir',str(out/'Packs'));self.assertEqual(r.returncode,0,r.stderr+r.stdout)
        (out/'Packs/scenery/manifest.tsv').write_text('harmed')
        r=self.run_binary('--packs-dir',str(out/'Packs'));self.assertNotEqual(r.returncode,0);self.assertIn('wrong size',r.stderr)
        r=self.run_binary('--roads','finland1');self.assertEqual(r.returncode,0,r.stderr+r.stdout);self.assertIn('OPENCMR2_ROADS=',r.stdout)
        self.assertNotEqual(self.run_binary('--textures=').returncode,0)
        self.assertNotEqual(self.run_binary('--textures=invalid').returncode,0)
        r=self.run_binary('--textures=original','--effect=spatial_aa=on','--effect=metalfx_spatial=on')
        self.assertEqual(r.returncode,0,r.stderr)

    @unittest.skipUnless(OVERLAY, 'separate platform IO probe')
    def test_actual_overlay_save_and_write_isolation(self):
        self.helper()
        r = self.run_binary('--cars', 'synthetic', '--mods-dir', 'owned zips')
        self.assertEqual(r.returncode, 0, r.stderr+r.stdout)
        self.assertEqual((self.profile/'enhancements/cars-test/sub.cin').read_text(), 'replacement car')
        r = self.run_binary('--cars', 'synthetic', '--mods-dir', 'owned zips', '--car-names', 'original')
        self.assertEqual(r.returncode, 0, r.stderr+r.stdout)
        self.assertEqual((self.profile/'Game/Cars/sub.cin').read_text(), 'user write')
        self.assertEqual((self.profile/'pps/progress.pps').read_bytes(), b'valuable profile')


if __name__ == '__main__':
    unittest.main()

# SPDX-License-Identifier: GPL-3.0-or-later
"""No original game artwork. All DDS/archives are generated synthetic fixtures."""
import gzip, hashlib, importlib.util, io, json, shutil, struct, subprocess, sys
import tempfile, unittest
from pathlib import Path
from unittest.mock import patch
from PIL import Image, ImageDraw

HERE = Path(__file__).parent
spec = importlib.util.spec_from_file_location('patcher', HERE / 'convert.py')
patcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patcher)


def dds():
    image = Image.new('RGBA', (32, 32))
    draw = ImageDraw.Draw(image)
    draw.ellipse((4, 2, 28, 22), fill=(40, 160, 60, 255))
    draw.rectangle((14, 18, 18, 31), fill=(100, 70, 40, 255))
    data = io.BytesIO()
    image.save(data, format='DDS')
    return data.getvalue()


def bfl(entries):
    body = bytearray()
    directory = bytearray()
    for leaf, raw in entries:
        offset = len(body)
        body.extend(raw)
        name = leaf.encode('ascii')
        directory.extend(struct.pack('<III', len(raw), offset, len(name)))
        directory.extend(name)
        directory.extend(bytes((-len(name)) % 4))
    return gzip.compress(b'CMPR' + bytes(4) + body + directory + struct.pack('<I', len(body)))


class Tests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = Path(self.tmp.name)
        self.input = self.base / 'game'
        self.input.mkdir()
        self.script = self.base / 'convert.py'
        shutil.copy(HERE / 'convert.py', self.script)
        shutil.copy(HERE / 'integer_filter.py', self.base / 'integer_filter.py')  # volume trees upscale with it
        self.output = self.base / 'private' / 'scenery-pack'
        self.raw = dds()
        self.index = {}
        categories = ['individual-tree', 'spectator', 'forest-strip', 'shadow-mask']
        for name, category in zip(['frahit', 'fralot', 'finhit', 'finlot'], categories):
            leaf = ('tre_md1' if category=='individual-tree' else name) + '.dds'
            (self.input / (name + '.bfl')).write_bytes(bfl([(leaf, self.raw)]))
            self.index[name + '.bfl/' + leaf] = {
                'sha256': hashlib.sha256(self.raw).hexdigest(),
                'width': 32, 'height': 32,
                'category': category, 'kind': 'tree' if category != 'spectator' else 'spectator'
            }
        self.write_index()
        self.before = {p.name: p.read_bytes() for p in self.input.iterdir()}

    def test_source_identity_records(self):
        r = subprocess.run([sys.executable, str(self.script), '--input-dir', str(self.input), '--output-dir', str(self.output)], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        lines = (self.output / 'source-identities.tsv').read_text().splitlines()
        self.assertEqual(len(lines), 2)
        for line in lines:
            key, size, digest = line.split('\t')
            self.assertEqual(int(size), len(self.raw))
            self.assertEqual(digest, hashlib.sha256(self.raw).hexdigest())
            self.assertIn(self.index[key]['category'], ['individual-tree', 'spectator'])

    def test_progress_output_during_prepare(self):
        # The pack step ran silently for minutes on a real Mac and looked hung: it must narrate phases.
        verify = self.run_patch('--check-only')
        self.assertIn('Reading originals 1/', verify.stdout)
        full = self.run_patch('--tree-geometry', 'crossed')
        self.assertIn('Reading originals 1/', full.stdout)
        self.assertIn('Converting assets 1/', full.stdout)
        self.assertLess(full.stdout.index('Converting assets 1/'), full.stdout.index('Created'))
        # The slow step is the per-asset conversion: the in-progress line must name the
        # asset being worked on BEFORE it runs, so a long conversion never leaves the
        # previous asset's name on screen (review finding on PR #386).
        self.assertIn('Converted 1/', full.stdout)
        self.assertLess(full.stdout.index('Converting assets 1/'), full.stdout.index('Converted 1/'))

    def tearDown(self):
        self.tmp.cleanup()

    def write_index(self):
        self.script.with_name('source-index.json').write_text(json.dumps(self.index))

    def run_patch(self, *args, ok=True):
        current = {str(p.relative_to(self.input)): p.read_bytes() for p in self.input.rglob('*') if p.is_file()}
        run = subprocess.run([sys.executable, str(self.script), '--input-dir', str(self.input),
                              '--output-dir', str(self.output), *args], capture_output=True, text=True)
        self.assertEqual(run.returncode == 0, ok, run.stdout + run.stderr)
        self.assertEqual(current, {str(p.relative_to(self.input)): p.read_bytes() for p in self.input.rglob('*') if p.is_file()})
        return run

    def test_articulated_demo_fixed_feet_and_distinct_arm(self):
        # Synthetic artwork only. Exercise exact authored mask/rotation/plate route.
        im=Image.new('RGBA',(128,128),(0,0,0,0));d=ImageDraw.Draw(im)
        d.rectangle((78,15,104,127),fill=(10,30,90,255))
        d.polygon([(64,13),(69,8),(96,4),(98,11),(75,16),(70,20)],fill=(220,180,140,255))
        poses=patcher.articulated_spectator(im)
        self.assertEqual(len(poses),4)
        self.assertNotEqual(poses[0].tobytes(),poses[2].tobytes())
        for pose in poses:self.assertEqual(pose.crop((0,70,128,128)).tobytes(),im.crop((0,70,128,128)).tobytes())
        self.assertEqual(poses[1].tobytes(),poses[3].tobytes())

    def test_foreground_limbs_high_low_and_fixed_feet(self):
        for size in (64,128):
            for name,r in patcher.FOREGROUND_LIMBS.items():
                im=Image.new('RGBA',(128,128),(0,0,0,0));d=ImageDraw.Draw(im)
                d.rectangle((0,65,127,127),fill=(20,30,60,255))
                d.polygon([tuple(p) for p in r['polygon']],fill=(220,180,140,255))
                source=im.resize((size,size),Image.Resampling.NEAREST)
                poses=patcher.foreground_limb_poses(source,name)
                self.assertEqual(len(poses),4)
                self.assertEqual(poses[0].size,(size*2,size*2))
                self.assertNotEqual(poses[0].tobytes(),poses[2].tobytes())
                for pose in poses:
                    self.assertEqual(pose.crop((0,int(size*1.4),size*2,size*2)).tobytes(),poses[0].crop((0,int(size*1.4),size*2,size*2)).tobytes())

    def test_finland_route_uses_authored_frames(self):
        oldroot=getattr(patcher,'root',None)
        try:
            patcher.root=self.base/'authored';patcher.root.mkdir()
            source=self.base/'person.dds'
            im=Image.new('RGBA',(128,128));ImageDraw.Draw(im).rectangle((0,0,127,127),fill=(80,120,140,255));im.save(source)
            for name in patcher.FINLAND_LIMBS:
                frames=patcher.spectator({'path':str(source),'archive':'finhit.bfl','texture':name+'.dds'},Path(name))
                self.assertEqual(len(frames),4)
        finally:patcher.root=oldroot

    def test_raised_pose_lifts_the_authored_forearm(self):
        # Synthetic artwork only: a body column with the authored spc_mn9a forearm sticking out sideways.
        im=Image.new('RGBA',(128,128),(0,0,0,0));d=ImageDraw.Draw(im)
        d.rectangle((40,15,66,127),fill=(10,30,90,255))
        d.polygon([tuple(p) for p in patcher.MN9A_ARM['polygon']],fill=(220,180,140,255))
        for size in (64,128):
            source=im.resize((size,size),Image.Resampling.NEAREST)
            raised=patcher.raised_pose(source,'spc_mn9a')
            self.assertEqual(raised.size,(size*2,size*2))
            k=size*2/128
            # Feet and lower body: unchanged.
            rest=source.resize((size*2,size*2),Image.Resampling.NEAREST)
            self.assertEqual(raised.crop((0,int(70*k),size*2,size*2)).tobytes(),rest.crop((0,int(70*k),size*2,size*2)).tobytes())
            a=raised.getchannel('A').load();px=raised.load()
            skin=lambda x,y:a[x,y]>0 and px[x,y][0]>150
            # The hand left its rest place and now sits above the elbow pivot.
            self.assertFalse(any(skin(int(x*k),int(y*k)) for x in range(90,98) for y in range(5,11)))
            self.assertTrue(any(skin(int(x*k),int(y*k)) for x in range(60,90) for y in range(0,8)))
        # Forearm points up (leaning 20 degrees outward) whatever its rest direction.
        self.assertAlmostEqual(patcher.raised_angle([0,0],[[10,0]]),70.0)
        self.assertAlmostEqual(patcher.raised_angle([0,0],[[-10,0]]),-70.0)
        self.assertAlmostEqual(patcher.raised_angle([0,0],[[0,10]]),160.0)  # hanging down: bounded

    def test_raised_fill_only_inside_the_body(self):
        # The vacated arm texels inside the body are filled from neighbours; outside they stay clear.
        src=Image.new('RGBA',(40,10),(0,0,0,0));ImageDraw.Draw(src).rectangle((0,0,19,9),fill=(50,60,70,255))
        mask=Image.new('L',src.size);ImageDraw.Draw(mask).rectangle((8,3,30,6),fill=255)
        base=src.copy();base.putalpha(Image.composite(Image.new('L',src.size),src.getchannel('A'),mask))
        out=patcher._fill_enclosed(base,mask,src)
        self.assertEqual(out.getpixel((10,4)),(50,60,70,255))
        self.assertEqual(out.getpixel((28,4))[3],0)

    def test_raised_frame_only_for_reviewed_atlases(self):
        oldroot=getattr(patcher,'root',None)
        try:
            patcher.root=self.base/'raised';patcher.root.mkdir()
            source=self.base/'person.dds'
            im=Image.new('RGBA',(128,128));ImageDraw.Draw(im).rectangle((20,10,100,127),fill=(80,120,140,255));im.save(source)
            for name in patcher.FOREGROUND_LIMBS.keys()|{'spc_mn9a'}:
                a={'path':str(source),'archive':'frahit.bfl','texture':name+'.dds'}
                raised=patcher.spectator_raised(a,Path(name))
                if name in patcher.RAISED_REVIEWED:
                    self.assertEqual(raised,str(Path(name)/'raised.tga'))
                    self.assertEqual(Image.open(patcher.root/raised).size,(256,256))
                else:self.assertIsNone(raised)
            self.assertIsNone(patcher.spectator_raised({'path':str(source),'archive':'grehit.bfl','texture':'spe_07.dds'},Path('x')))
        finally:patcher.root=oldroot

    def test_full_output_and_feet(self):
        self.run_patch()
        rows = self.output.joinpath('manifest.tsv').read_text().splitlines()
        self.assertEqual(len(rows), 3)
        people = sorted(self.output.glob('spectators/*/*/*.tga'))
        self.assertEqual(len(people), 12)
        first = Image.open(people[0]).convert('RGBA')
        for frame in people:
            image = Image.open(frame).convert('RGBA')
            self.assertEqual(image.size, (64, 64))
            self.assertEqual(image.crop((0, 45, 64, 64)).tobytes(), first.crop((0, 45, 64, 64)).tobytes())
        objs=list(self.output.glob('trees/*/*/*.obj'));self.assertTrue(objs)
        self.assertTrue(objs[0].read_text().startswith('# opencmr2-source-canvas-1 32 32\n'))
        self.assertTrue('source-fitted-interpolated' in self.output.joinpath('coverage.json').read_text())
        self.assertFalse(list(self.output.rglob('*.dds')))
        self.assertFalse(list(self.output.rglob('*.bfl')))
        self.run_patch(ok=False)

    def test_reviewed_crossed_scope_and_shell_fallback(self):
        self.assertEqual(patcher.CROSSED_CANDIDATES,{
            ('finhit.bfl','tre_fir2'),('finlot.bfl','tre_fir2'),
            ('finhit.bfl','tre_fr3'),('finlot.bfl','tre_fr3'),
            ('frahit.bfl','tre_md2'),('fralot.bfl','tre_md2')})
        # Same verified synthetic full-canvas source, new mapping name.
        old='frahit.bfl/tre_md1.dds';rec=self.index.pop(old)
        self.index['frahit.bfl/tre_md2.dds']=rec
        (self.input/'frahit.bfl').write_bytes(bfl([('tre_md2.dds',self.raw)]))
        self.write_index();self.run_patch('--tree-geometry','shell')
        self.assertFalse(list(self.output.glob('trees/*/*/tree.obj')))
        shutil.rmtree(self.output);self.run_patch('--tree-geometry','crossed')
        objs=list(self.output.glob('trees/*/*/tree.obj'));self.assertEqual(len(objs),1)
        self.assertTrue(objs[0].read_text().startswith('# opencmr2-source-canvas-1 32 32'))
        coverage=json.loads((self.output/'coverage.json').read_text())
        self.assertEqual(next(x for x in coverage if x['texture']=='tre_md2.dds')['status'],'source-fitted-interpolated')

    def test_all_trees_builds_the_reviewed_trees_the_new_way_too(self):
        # tre_md1, tre_md4 and tre_fir1 kept the first generation's lathe-turned crown: stacked discs with the leaves smeared
        # around them, next to volume trees (France 1). Without --all-trees they stay as reviewed.
        self.run_patch('--all-trees')
        coverage=json.loads((self.output/'coverage.json').read_text())
        status=next(x for x in coverage if x['texture']=='tre_md1.dds')['status']
        self.assertTrue(status.startswith('adaptive-'),status)
        self.assertEqual(len(list(self.output.glob('trees/*/tre_md1/tree.obj'))),1)
        self.assertFalse(list(self.output.glob('trees/*/tre_md1/crown.tga')))
        self.assertIn('\ttre_md1.dds\ttrees/',self.output.joinpath('manifest.tsv').read_text())

    def test_manifest_paths_are_ones_the_game_accepts(self):
        # SafePath (game/SceneryPackFormat.h) refuses backslashes, drive letters, absolute paths and "..": seen on Windows, where
        # Path turns into backslashes. Trees and every spectator frame.
        self.run_patch('--all-trees')
        rows=[line.split('\t') for line in self.output.joinpath('manifest.tsv').read_text().splitlines()[1:]]
        self.assertTrue({'tree','spectator'}<={row[0] for row in rows})
        for row in rows:
            for path in [row[3]]+(row[4].replace('|',',').split(',') if row[0]=='spectator' else []):
                self.assertNotRegex(path,r'\\|:|^/|(^|/)\.\.(/|$)')
                self.assertTrue((self.output/path).is_file(),path)

    def test_crossed_candidate(self):
        self.run_patch('--tree-geometry','crossed')
        metadata=json.loads(next(self.output.glob('trees/*/*/recipe.json')).read_text())
        self.assertEqual(metadata['triangles'],80)
        self.assertIn('not full3D',metadata['geometry'])
        self.assertIn('bottom6%',metadata['alpha_changes'])
        self.assertFalse(list(self.output.glob('trees/*/*/crown.tga')))
        # Devin #385: crossed trees must not carry the shell-only textures tree() wrote first.
        self.assertFalse(list(self.output.glob('trees/*/*/cap.tga')))
        self.assertFalse(list(self.output.glob('trees/*/*/core.tga')))
        before={str(p.relative_to(self.output)):p.read_bytes() for p in self.output.rglob('*') if p.is_file()}
        shutil.rmtree(self.output);self.run_patch('--tree-geometry','crossed')
        self.assertEqual(before,{str(p.relative_to(self.output)):p.read_bytes() for p in self.output.rglob('*') if p.is_file()})

    def test_atlas_projection_matches_nearest_silhouette_with_earliest_ties(self):
        # Sparse silhouettes can skip several rows; also cover the single-row
        # scale, odd spacing, ties, and extrapolation at both ends.
        for ys in ((4,), (2, 4, 9, 10, 20), (0, 3, 7, 18, 21)):
            rows = [(y, 0, 1) for y in ys]
            height = (ys[-1] + 5) * 4
            expected = [min(range(len(ys)), key=lambda k: abs(ys[k] - iy / 4))
                        for iy in range(height)]
            self.assertEqual(list(patcher.atlas_silhouette_indices(rows, height)), expected)

    def test_crossed_tree_opens_source_once(self):
        source = self.base / 'source.dds'
        source.write_bytes(self.raw)
        original_open = Image.open
        for texture in ('tre_md1.dds', 'tre_fir2.dds'):
            with self.subTest(texture=texture), patch.object(patcher, 'root', self.output), \
                 patch.object(Image, 'open', wraps=original_open) as opening:
                result = patcher.crossed_tree({'path': source, 'texture': texture}, Path(texture))
                self.assertTrue((self.output / result).is_file())
                self.assertEqual(sum(call.args[0] == source for call in opening.call_args_list), 1,
                                 'crossed tree should not reopen the same source')

    def test_crossed_tree_does_not_write_shell_only_textures(self):
        source = self.base / 'source.dds'
        source.write_bytes(self.raw)
        original_save = Image.Image.save
        written = []

        def track_save(image, path, *args, **kwargs):
            written.append(Path(path).name)
            return original_save(image, path, *args, **kwargs)

        with patch.object(patcher, 'root', self.output), patch.object(Image.Image, 'save', track_save):
            for texture in ('tre_md1.dds', 'tre_fir2.dds'):
                with self.subTest(texture=texture):
                    written.clear()
                    patcher.crossed_tree({'path': source, 'texture': texture}, Path(texture))
                    self.assertEqual(written, ['trunk.tga', 'crossed.tga'])
            written.clear()
            patcher.tree({'path': source, 'texture': 'tre_md1.dds'}, Path('shell'))
            self.assertCountEqual(written, ['trunk.tga', 'cap.tga', 'crown.tga', 'core.tga'])

    def test_crossed_tree_skips_shell_face_normals(self):
        source = self.base / 'source.dds'
        source.write_bytes(self.raw)
        with patch.object(patcher, 'root', self.output):
            for texture in ('tre_md1.dds', 'tre_fir2.dds'):
                with self.subTest(texture=texture), patch.object(patcher.np, 'cross', wraps=patcher.np.cross) as cross:
                    patcher.crossed_tree({'path': source, 'texture': texture}, Path(texture))
                    cross.assert_not_called()
            with patch.object(patcher.np, 'cross', wraps=patcher.np.cross) as cross:
                patcher.tree({'path': source, 'texture': 'tre_md1.dds'}, Path('shell'))
                cross.assert_called()

    def test_tree_generation_is_deterministic(self):
        self.run_patch();before={str(p.relative_to(self.output)):p.read_bytes() for p in self.output.rglob('*') if p.is_file()}
        shutil.rmtree(self.output);self.run_patch()
        self.assertEqual(before,{str(p.relative_to(self.output)):p.read_bytes() for p in self.output.rglob('*') if p.is_file()})

    def test_unsupported_tree_stays_original(self):
        key=next(iter(self.index));rec=self.index.pop(key)
        key='frahit.bfl/tre_fr1.dds';self.index[key]=rec;self.write_index()
        (self.input/'frahit.bfl').write_bytes(bfl([('tre_fr1.dds',self.raw)]))
        self.run_patch();self.assertFalse(list(self.output.glob('trees/*/*/*.obj')))
        self.assertEqual(len(self.output.joinpath('manifest.tsv').read_text().splitlines()),2)
        self.assertTrue('retained-original' in self.output.joinpath('coverage.json').read_text())

    def test_all_trees_card_without_stem_data_builds_crown_only(self):
        # A card with no opaque texels in the middle 40% of its stem rows has no stem data (Greece tre_40 in the native log).
        # --all-trees must not abort the pack; it builds the crown with no invented stem.
        image = Image.new('RGBA', (32, 32)); d = ImageDraw.Draw(image); d.ellipse((0, 0, 9, 31), fill=(40, 160, 60, 255)); d.ellipse((22, 0, 31, 31), fill=(40, 160, 60, 255))
        data = io.BytesIO(); image.save(data, format='DDS'); raw = data.getvalue()
        (self.input / 'frahit.bfl').write_bytes(bfl([('tre_xx9.dds', raw)]))
        self.index.pop('frahit.bfl/tre_md1.dds')
        self.index['frahit.bfl/tre_xx9.dds'] = {'sha256': hashlib.sha256(raw).hexdigest(), 'width': 32, 'height': 32,
                                                'category': 'individual-tree', 'kind': 'tree'}
        self.write_index()
        self.run_patch('--tree-geometry', 'shell', '--all-trees')
        # A dense card takes the silhouette volume: it shows the card's own stem planes and never builds a trunk.
        self.assertIn('adaptive-volume-', self.output.joinpath('coverage.json').read_text())
        folder = next(self.output.glob('trees/*/tre_xx9'))
        self.assertNotIn('usemtl trunk', (folder / 'tree.obj').read_text())

    def test_all_trees_reuses_classified_image_on_stem_fallback(self):
        image = Image.new('RGBA', (32, 32)); draw = ImageDraw.Draw(image)
        draw.ellipse((0, 0, 9, 31), fill=(40, 160, 60, 255))
        draw.ellipse((22, 0, 31, 31), fill=(40, 160, 60, 255))
        buffer = io.BytesIO(); image.save(buffer, format='DDS'); raw = buffer.getvalue()
        leaf = 'tre_xx9.dds'
        (self.input/'frahit.bfl').write_bytes(bfl([(leaf, raw)]))
        self.index.pop('frahit.bfl/tre_md1.dds')
        self.index['frahit.bfl/'+leaf] = {'sha256': hashlib.sha256(raw).hexdigest(), 'width': 32,
                                         'height': 32, 'category': 'individual-tree', 'kind': 'tree'}
        self.write_index()
        argv = [str(self.script),'--input-dir',str(self.input),'--output-dir',str(self.output),
                '--all-trees','--tree-geometry','crossed']
        with patch.object(patcher, '__file__', str(self.script)), patch.object(patcher, 'root', None), \
             patch.object(sys, 'argv', argv), patch.object(Image, 'open', wraps=Image.open) as opened:
            patcher.main()
        self.assertIn('adaptive-crossed-no-stem-data', (self.output/'coverage.json').read_text())
        counts = sum(isinstance(call.args[0], (str, Path)) and Path(call.args[0]).name==leaf
                     for call in opened.call_args_list)
        self.assertEqual(counts, 1, 'reuse the classified DDS even when retrying without a stem')

    def test_check_only(self):
        self.run_patch('--check-only')
        self.assertFalse(self.output.exists())

    def test_missing_duplicate_and_symlink(self):
        one = self.input / 'frahit.bfl'
        one.unlink()
        self.run_patch(ok=False)
        self.assertFalse(self.output.exists())
        one.write_bytes(bfl([('tre_md1.dds', self.raw)]))
        nested = self.input / 'nested'
        nested.mkdir()
        shutil.copy(one, nested / one.name)
        self.run_patch(ok=False)
        (nested / one.name).unlink()
        one.unlink()
        one.symlink_to(self.base / 'outside.bfl')
        (self.base / 'outside.bfl').write_bytes(bfl([('tre_md1.dds', self.raw)]))
        self.run_patch(ok=False)
        self.assertFalse(self.output.exists())

    def test_wrong_hash_and_dimensions(self):
        key = next(iter(self.index))
        self.index[key]['sha256'] = '0' * 64
        self.write_index()
        self.run_patch(ok=False)
        self.assertFalse(self.output.exists())
        self.index[key]['sha256'] = hashlib.sha256(self.raw).hexdigest()
        self.index[key]['width'] = 99
        self.write_index()
        self.run_patch(ok=False)
        self.assertFalse(self.output.exists())

    def test_inside_and_nonempty_output(self):
        self.output = self.input / 'pack'
        self.run_patch(ok=False)
        self.output = self.base / 'pack'
        self.output.mkdir()
        self.output.joinpath('mine').write_text('retain')
        self.run_patch(ok=False)
        self.assertEqual(self.output.joinpath('mine').read_text(), 'retain')

    def test_archive_scan_does_not_copy_whole_body(self):
        archive = self.base / 'probe.bfl'
        archive.write_bytes(bfl([('kept.dds', self.raw), ('skipped.bin', b'0' * 8192)]))
        key = 'probe.bfl/kept.dds'
        index = {key: {'width': 32, 'height': 32, 'sha256': hashlib.sha256(self.raw).hexdigest()}}
        real_open = gzip.open
        large_slices, read_limits = [], []

        class ObservedBlob(bytes):
            def __getitem__(self, item):
                if isinstance(item, slice) and len(range(*item.indices(len(self)))) >= len(self) - 8:
                    large_slices.append(item)
                return super().__getitem__(item)

        class ObservedStream:
            def __enter__(self):
                return self

            def __exit__(self, *exc):
                return False

            def read(self, limit):
                read_limits.append(limit)
                with real_open(archive, 'rb') as stream:
                    return ObservedBlob(stream.read(limit))

        with patch.object(gzip, 'open', return_value=ObservedStream()):
            self.assertEqual(patcher.read_archive(archive, 'probe.bfl', index), {key: self.raw})
        self.assertEqual(read_limits, [256 * 1024 * 1024 + 1])
        self.assertEqual(large_slices, [], 'scanning the BFL directory must not copy its full body')

    def test_corrupt_archive(self):
        for raw in [b'not gzip', gzip.compress(b'bad'),
                    gzip.compress(b'CMPR' + bytes(4) + struct.pack('<I', 99999)),
                    bfl([('../x', self.raw)]), bfl([('frahit.dds', self.raw), ('frahit.dds', self.raw)])]:
            path = self.base / 'broken.bfl'
            path.write_bytes(raw)
            with self.assertRaises(Exception):
                patcher.read_archive(path, 'frahit.bfl', self.index)

    def test_generation_failure_leaves_no_partial_output(self):
        # A valid transparent DDS passes input identity but has no tree silhouette.
        empty = io.BytesIO()
        Image.new('RGBA', (32, 32)).save(empty, format='DDS')
        raw = empty.getvalue()
        key = next(iter(self.index))
        self.index[key]['sha256'] = hashlib.sha256(raw).hexdigest()
        self.write_index()
        (self.input / 'frahit.bfl').write_bytes(bfl([('tre_md1.dds', raw)]))
        self.before['frahit.bfl'] = (self.input / 'frahit.bfl').read_bytes()
        self.run_patch(ok=False)
        self.assertFalse(self.output.exists())
        self.assertFalse(list(self.output.parent.glob('.cmr2-patch-*')))

    def test_sparse_versus_dense_crown(self):
        import numpy as np
        dense = np.zeros((256, 128), np.uint8)
        dense[10:180, 20:108] = 255            # solid crown block
        dense[180:256, 60:68] = 255            # trunk
        sparse = np.zeros((256, 128), np.uint8)
        for row in range(10, 180, 6):
            sparse[row:row + 2, 20:108] = 255  # thin branch rows, mostly gaps
        sparse[:, 62:66] = 255
        self.assertFalse(patcher.is_sparse(dense))
        self.assertTrue(patcher.is_sparse(sparse))
        cut, last = patcher.crown_profile(dense)
        self.assertTrue(0.5 < cut < 0.9, cut)

    def test_generic_sway_does_not_allocate_per_pixel_coordinate_grids(self):
        source = self.base / 'source.dds'
        source.write_bytes(self.raw)
        grids = []
        original = patcher.np.mgrid

        class RecordGridReads:
            def __getitem__(self, key):
                grids.append(key)
                return original[key]

        with patch.object(patcher, 'root', self.output), patch.object(patcher.np, 'mgrid', RecordGridReads()):
            rel = Path('sway')
            frames = patcher.spectator({'path': source, 'texture': 'generic.dds'}, rel)
        self.assertEqual(len(frames), 12)
        self.assertEqual(grids, [], 'generic sway needs row offsets, not per-pixel coordinates')

    def test_generic_sway_preserves_bob_edges_and_transparent_fill(self):
        # Distinct RGBA bytes (including RGB under zero alpha) catch
        # wrong source coordinates as well as wrong edge fill.
        import math
        np = patcher.np
        for size in ((1, 1), (17, 63), (128, 128)):
            src = np.random.default_rng(sum(size)).integers(0, 256, (*size[::-1], 4), dtype=np.uint8)
            path = self.base / 'generic.png'
            image = Image.fromarray(src)
            image.save(path)
            doubled = np.array(image.resize((size[0]*2, size[1]*2), Image.Resampling.NEAREST))
            h, w = doubled.shape[:2]
            for gain in (1.0, 1.75, 4.0):
                with self.subTest(size=size, gain=gain), patch.object(patcher, 'root', self.output), patch.object(patcher, 'ANIM_GAIN', gain):
                    frames = patcher.spectator({'path': path}, Path('sway'))
                    for i, frame in enumerate(frames):
                        expected = np.zeros_like(doubled)
                        for y in range(h):
                            weight = max(0, (.70-y/h)/.70)
                            dx = round(math.sin(i*math.tau/12)*max(1,w*.009)*gain*weight**2)
                            dy = round(abs(math.sin(i*math.tau/12*2))*h*.012*(gain-1.0)*weight)
                            if y+dy >= h:
                                continue
                            for x in range(w):
                                if 0 <= x-dx < w:
                                    expected[y,x] = doubled[y+dy,x-dx]
                        with Image.open(self.output / frame) as actual:
                            self.assertEqual(actual.tobytes(), expected.tobytes(), frame)

    def test_animation_gain_scales_limb_angle_and_defaults_to_one(self):
        self.assertEqual(patcher.ANIM_GAIN, 1.0)
        self.assertEqual(patcher.gained(20.0), 20.0)
        patcher.ANIM_GAIN = 3.0
        try:
            self.assertEqual(patcher.gained(20.0), 60.0)
            self.assertEqual(patcher.gained(-90.0), -110.0)   # clamped
        finally:
            patcher.ANIM_GAIN = 1.0



def atlas_card(trees, size=(64, 64), touching=False):
    """Synthetic multi-tree card: an ellipse crown on a stem per (x0, y0, x1, y1) cell, optional stray speck."""
    image = Image.new('RGBA', size); draw = ImageDraw.Draw(image)
    for x0, y0, x1, y1 in trees:
        mid = (x0 + x1) // 2
        draw.ellipse((x0, y0, x1 - 1, y0 + (y1 - y0) * 3 // 4), fill=(40, 160, 60, 255))
        draw.rectangle((mid - 1, y0 + (y1 - y0) // 2, mid + 1, y1 - 1), fill=(100, 70, 40, 255))
    return image


class AtlasSplitTests(unittest.TestCase):
    """Multi-tree atlas cards (tre_3ab, bsh_405, ...): split into trees, one converted tree per tree, matched to the
    stage billboard by its UV rectangle (game/SceneryAtlas.h mirrors atlas_select)."""

    def boxes(self, image, cells=None):
        alpha = __import__('numpy').array(image)[:, :, 3]
        return [box for _, box in patcher.split_atlas(alpha, cells)]

    def test_side_by_side_trees_split_on_the_empty_column_gap(self):
        self.assertEqual(self.boxes(atlas_card([(2, 0, 30, 64), (34, 4, 62, 64)])), [(2, 0, 30, 64), (34, 4, 62, 64)])

    def test_top_bottom_and_quadrant_cards(self):
        self.assertEqual(self.boxes(atlas_card([(0, 0, 64, 30), (0, 34, 64, 64)])), [(0, 0, 64, 30), (0, 34, 64, 64)])
        quad = atlas_card([(0, 0, 30, 30), (34, 0, 64, 30), (0, 34, 30, 64), (34, 34, 64, 64)])
        self.assertEqual(len(self.boxes(quad)), 4)

    def test_stray_speck_joins_its_neighbour_instead_of_becoming_a_tree(self):
        image = atlas_card([(2, 0, 30, 64), (40, 4, 62, 64)]); image.putpixel((35, 10), (40, 160, 60, 255))
        boxes = self.boxes(image)
        self.assertEqual(len(boxes), 2)
        self.assertEqual(boxes[1][0], 35, 'the speck widens the nearer tree box')

    def test_overlapping_trees_need_reviewed_cells(self):
        image = atlas_card([(0, 0, 36, 64), (28, 0, 64, 64)])
        self.assertEqual(len(self.boxes(image)), 1, 'no empty gap: no automatic split')
        boxes = self.boxes(image, [[0, 0, .5, 1], [.5, 0, 1, 1]])
        self.assertEqual(len(boxes), 2)
        self.assertTrue(boxes[0][2] <= 32 and boxes[1][0] >= 32, 'each box stays inside its cell')
        with self.assertRaises(ValueError):
            self.boxes(atlas_card([(0, 0, 30, 64)]), [[0, 0, .5, 1], [.5, 0, 1, 1]])
        with self.assertRaises(ValueError):
            patcher.atlas_crops(image)  # an atlas that does not split fails the pack instead of one wide tree

    def test_crops_clear_the_neighbour_and_keep_a_transparent_margin(self):
        import numpy as np
        image = atlas_card([(0, 0, 36, 64), (28, 0, 64, 64)])
        crops = patcher.atlas_crops(image, [[0, 0, .5, 1], [.5, 0, 1, 1]])
        for (canvas, box, crop), cell in zip(crops, [(0, 32), (32, 64)]):
            self.assertEqual(crop.size, (canvas[2] - canvas[0], canvas[3] - canvas[1]))
            self.assertTrue(cell[0] <= canvas[0] and canvas[2] <= cell[1], 'the canvas never reaches into the neighbour cell')
            self.assertTrue(canvas[0] <= box[0] and box[2] <= canvas[2])
        sides = patcher.atlas_crops(atlas_card([(4, 0, 28, 64), (36, 4, 60, 64)]))
        (canvas, box, crop) = sides[0]
        self.assertEqual((canvas[0], canvas[2]), (box[0] - patcher.ATLAS_PAD, box[2] + patcher.ATLAS_PAD))
        a = np.array(crop)[:, :, 3]
        self.assertFalse(a[:, :patcher.ATLAS_PAD].any() or a[:, -patcher.ATLAS_PAD:].any())

    def test_billboard_rectangle_selects_one_tree_with_tolerance(self):
        two = [(8 / 256, 4 / 256, 120 / 256, 1), (136 / 256, 0, 250 / 256, 1)]
        self.assertEqual(patcher.atlas_select((0, 0, .5, 1), two), 0)
        self.assertEqual(patcher.atlas_select((.5, .001, 1, 1), two), 1)
        self.assertEqual(patcher.atlas_select((.02, 0, .52, 1), two), 0, 'near miss')
        self.assertEqual(patcher.atlas_select((0, 0, 1, 1), two), -1, 'both trees: original card')
        self.assertEqual(patcher.atlas_select((.25, 0, .75, 1), two), -1, 'half of each')
        self.assertEqual(patcher.atlas_select((0, 0, .3, 1), two), -1, 'too little of the tree')
        self.assertEqual(patcher.atlas_select((.4, 0, .75, 1), two), -1, 'a third of the neighbour')

    def test_whole_card_selects_every_tree_it_shows(self):
        # Challenge bsh_02: a billboard showing the whole card draws both bushes, laid out as on the card.
        two = [(8 / 256, 4 / 256, 120 / 256, 1), (136 / 256, 0, 250 / 256, 1)]
        self.assertEqual(patcher.atlas_select_all((0, 0, 1, 1), two), [0, 1])
        self.assertEqual(patcher.atlas_select_all((0, 0, .5, 1), two), [0])
        self.assertEqual(patcher.atlas_select_all((.25, 0, .75, 1), two), [], 'a cut tree keeps the original card')
        self.assertEqual(patcher.atlas_select_all((.3, 0, 1, 1), two), [])
        self.assertEqual(patcher.atlas_select_all((0, 0, .3, 1), two), [])
        stacked = [(0, 0, 1, .5), (0, .5, 1, 1)]
        self.assertEqual(patcher.atlas_select_all((0, 0, 1, 1), stacked), [0, 1])
        self.assertEqual(patcher.atlas_select_all((0, 0, 1, 1), [(0, 0, .5, .5)] * 5), [], 'more than the runtime draws')

    def test_placement_string_matches_the_runtime_format(self):
        self.assertEqual(patcher.placement(256, 256, (0, 0, 128, 256), (8, 4, 120, 256)), '256,256,0,0,128,256,8,4,120,256')


class AtlasConvertTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(); base = Path(self.tmp.name)
        self.input = base / 'game'; self.input.mkdir(); self.output = base / 'private' / 'pack'
        self.script = base / 'convert.py'; shutil.copy(HERE / 'convert.py', self.script)
        shutil.copy(HERE / 'integer_filter.py', base / 'integer_filter.py')
        card = atlas_card([(2, 0, 30, 64), (34, 4, 62, 64)]); data = io.BytesIO(); card.save(data, format='DDS'); self.raw = data.getvalue()
        single = io.BytesIO(); atlas_card([(8, 0, 56, 64)]).save(single, format='DDS'); self.single = single.getvalue()
        (self.input / 'itahit.bfl').write_bytes(bfl([('tre_3ab.dds', self.raw), ('tre_05a.dds', self.single)]))
        rec = lambda raw, category: {'sha256': hashlib.sha256(raw).hexdigest(), 'width': 64, 'height': 64, 'kind': 'tree', 'category': category}
        (base / 'source-index.json').write_text(json.dumps({'itahit.bfl/tre_05a.dds': rec(self.single, 'individual-tree')}))
        atlases = {'itahit.bfl/tre_3ab.dds': {k: v for k, v in rec(self.raw, 'multi-tree-atlas').items() if k != 'kind'}}
        (base / 'atlas-index.json').write_text(json.dumps({'schema': 'opencmr2-atlas-index-1', 'atlases': atlases}))
        self.base = base

    def tearDown(self):
        self.tmp.cleanup()

    def run_patch(self, *args):
        return subprocess.run([sys.executable, str(self.script), '--input-dir', str(self.input), '--output-dir', str(self.output), *args], capture_output=True, text=True)

    def test_atlas_converts_one_tree_per_tree_with_placements(self):
        r = self.run_patch('--all-trees'); self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        rows = [l.split('\t') for l in (self.output / 'manifest.tsv').read_text().splitlines()[1:]]
        atlas = [r for r in rows if r[0] == 'tree-atlas']
        self.assertEqual([r[2] for r in atlas], ['tre_3ab.dds', 'tre_3ab.dds'])
        boxes = []
        for row in atlas:
            numbers = [int(v) for v in row[4].split(',')]
            self.assertEqual(numbers[:2], [64, 64])
            canvas, box = numbers[2:6], numbers[6:10]; boxes.append([box[0] / 64, box[1] / 64, box[2] / 64, box[3] / 64])
            header = (self.output / row[3]).read_text().splitlines()[0].split()
            self.assertEqual(header[:2], ['#', 'opencmr2-source-canvas-1'])
            self.assertEqual([int(header[2]), int(header[3])], [canvas[2] - canvas[0], canvas[3] - canvas[1]], 'OBJ canvas is the crop')
        self.assertNotEqual(atlas[0][3], atlas[1][3])
        self.assertEqual(patcher.atlas_select((0, 0, .5, 1), boxes), 0)
        self.assertEqual(patcher.atlas_select((.5, 0, 1, 1), boxes), 1)
        single = [r for r in rows if r[0] == 'tree']
        self.assertEqual(len(single), 1); self.assertEqual(single[0][4].split(',')[:6], ['64', '64', '0', '0', '64', '64'])
        identities = (self.output / 'source-identities.tsv').read_text()
        self.assertIn('itahit.bfl/tre_3ab.dds\t%d\t%s' % (len(self.raw), hashlib.sha256(self.raw).hexdigest()), identities)
        coverage = {c['texture']: c['status'] for c in json.loads((self.output / 'coverage.json').read_text())}
        self.assertTrue(coverage['tre_3ab.dds'].startswith('atlas-2:'))

    def test_trunk_atlas_converts_each_trunk_as_crossed_planes(self):
        # Sweden tre_sd2c: two trunks side by side, stacked under the tre_sd2a crowns. Each trunk becomes crossed planes
        # of its own crop, with no invented crown or stem.
        index = json.loads((self.base / 'atlas-index.json').read_text())
        trunks = atlas_card([(10, 0, 18, 64), (44, 0, 52, 64)]); data = io.BytesIO(); trunks.save(data, format='DDS'); raw = data.getvalue()
        (self.input / 'swehit.bfl').write_bytes(bfl([('tre_sd2c.dds', raw)]))
        index['atlases']['swehit.bfl/tre_sd2c.dds'] = {'sha256': hashlib.sha256(raw).hexdigest(), 'width': 64, 'height': 64, 'category': 'multi-trunk-atlas'}
        (self.base / 'atlas-index.json').write_text(json.dumps(index))
        r = self.run_patch('--all-trees'); self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        rows = [l.split('\t') for l in (self.output / 'manifest.tsv').read_text().splitlines()[1:]]
        trunk = [r for r in rows if r[2] == 'tre_sd2c.dds']
        self.assertEqual([r[0] for r in trunk], ['tree-atlas', 'tree-atlas'])
        coverage = {c['texture']: c['status'] for c in json.loads((self.output / 'coverage.json').read_text())}
        self.assertEqual(coverage['tre_sd2c.dds'], 'atlas-2:trunk-crossed,trunk-crossed')
        for row in trunk:
            obj = (self.output / row[3]).read_text()
            self.assertNotIn('usemtl trunk', obj, 'no invented stem')
            self.assertEqual(obj.count('usemtl crown'), 1)

    def test_atlas_stays_original_without_all_trees(self):
        r = self.run_patch(); self.assertEqual(r.returncode, 0, r.stderr)
        self.assertNotIn('tree-atlas', (self.output / 'manifest.tsv').read_text())

    def test_atlas_index_must_agree_with_source_index(self):
        index = json.loads((self.base / 'source-index.json').read_text())
        index['itahit.bfl/tre_3ab.dds'] = {'sha256': '0' * 64, 'width': 64, 'height': 64, 'kind': 'tree', 'category': 'individual-tree'}
        (self.base / 'source-index.json').write_text(json.dumps(index))
        r = self.run_patch('--all-trees'); self.assertNotEqual(r.returncode, 0)
        self.assertIn('disagrees', r.stderr)


class AtlasIndexTests(unittest.TestCase):
    def test_pinned_atlases(self):
        doc = json.loads((HERE / 'atlas-index.json').read_text()); atlases = doc['atlases']
        self.assertEqual(doc['schema'], 'opencmr2-atlas-index-1')
        source = json.loads((HERE / 'source-index.json').read_text())
        stems = {k.split('/')[1][:-4] for k in atlases}
        self.assertEqual(stems, {'tre_sd1a', 'tre_sd2a', 'tre_sd2c', 'tre_sd4a', 'tre_sd7a', 'tre_sd10a', 'tre_sd12a', 'tre_sd16a', 'tre_sd18a',
                                 'tre_3ab', 'tre_3cd', 'tre_06cd', 'bsh_02', 'bsh_gr2', 'tre_40', 'tre_sp2', 'tre_bs1', 'tre_gr2', 'bsh_405',
                                 'bsh_406', 'shr_lf4a', 'tre_bt1', 'tre_fr9a', 'shr_fr1'})
        # Greece shr_fr1: the hi card is one tree, the lo card two side by side (the lo stages show its left half).
        self.assertEqual(len(atlases), 2 * len(stems) - 1, 'hi and lo card for each, lo only for shr_fr1')
        self.assertNotIn('grehit.bfl/shr_fr1.dds', atlases)
        self.assertEqual(atlases['grelot.bfl/shr_fr1.dds']['cells'], [[0, 0, .5, 1], [.5, 0, 1, 1]])
        self.assertEqual(atlases['swehit.bfl/tre_sd2c.dds']['category'], 'multi-trunk-atlas')
        self.assertEqual(atlases['swelot.bfl/tre_sd2a.dds']['category'], 'multi-tree-atlas')
        for key, rec in atlases.items():
            archive = key.split('/')[0]
            self.assertTrue(archive.endswith(('hit.bfl', 'lot.bfl')))
            self.assertRegex(rec['sha256'], '^[0-9a-f]{64}$')
            self.assertIn(rec['category'], ('multi-tree-atlas', 'multi-bush-atlas', 'multi-trunk-atlas'))
            for cell in rec.get('cells', []):
                self.assertTrue(0 <= cell[0] < cell[2] <= 1 and 0 <= cell[1] < cell[3] <= 1)
            if key in source: self.assertEqual(source[key]['sha256'], rec['sha256'])
        self.assertEqual({k for k in atlases if k in source}, {'gre%s.bfl/%s.dds' % (d, s) for d in ('hit', 'lot') for s in ('tre_40', 'tre_sp2', 'tre_bs1', 'tre_gr2')} | {'grelot.bfl/shr_fr1.dds'})
        merged = patcher.merge_atlas_index(source, HERE / 'atlas-index.json')
        self.assertEqual(merged['grehit.bfl/tre_40.dds']['category'], 'multi-tree-atlas')


class CountryIndexTests(unittest.TestCase):
    # Hash-pinned cards added per country: (archive, category) -> count. A card whose
    # bytes already match an indexed card (e.g. Greece spe_05 == France spe_05) is NOT
    # re-added: the runtime routes by stem + exact DDS hash, so it is already covered.
    EXPECTED={
        ('grehit.bfl','spectator'):5,('grelot.bfl','spectator'):5,
        ('grehit.bfl','individual-bush'):2,('grelot.bfl','individual-bush'):2,
        ('grehit.bfl','individual-tree'):4+10,('grelot.bfl','individual-tree'):4+10,
        ('swehit.bfl','spectator'):1,('swelot.bfl','spectator'):1,
        ('swehit.bfl','individual-bush'):3,('swelot.bfl','individual-bush'):3,
        ('swehit.bfl','individual-tree'):2,('swelot.bfl','individual-tree'):2,
        ('itahit.bfl','individual-bush'):7,('italot.bfl','individual-bush'):7,
        ('itahit.bfl','individual-tree'):14,('italot.bfl','individual-tree'):14,
        # auslot has no shr_sm1a/shr_sm2a/tre_tl1a member.
        ('aushit.bfl','individual-bush'):8,('auslot.bfl','individual-bush'):6,
        ('aushit.bfl','individual-tree'):24,('auslot.bfl','individual-tree'):23,
        ('kenhit.bfl','spectator'):4,('kenlot.bfl','spectator'):4,
        ('kenhit.bfl','individual-bush'):7,('kenlot.bfl','individual-bush'):7,
        ('kenhit.bfl','individual-tree'):37,('kenlot.bfl','individual-tree'):37,
        # uklot has no tre_bli member. Japan's single trees are byte-identical to these UK cards.
        ('ukhit.bfl','individual-bush'):6,('uklot.bfl','individual-bush'):6,
        ('ukhit.bfl','individual-tree'):40,('uklot.bfl','individual-tree'):39,
    }
    def setUp(self):
        self.index=json.loads((HERE/'source-index.json').read_text())

    def test_country_counts(self):
        countries={a for a,_ in self.EXPECTED}
        seen={}
        for key,rec in self.index.items():
            archive=key.split('/')[0]
            if archive in countries and rec['category'] in ('spectator','individual-bush','individual-tree'):
                seen[(archive,rec['category'])]=seen.get((archive,rec['category']),0)+1
        self.assertEqual(seen,self.EXPECTED)

    def test_no_duplicate_source_bytes(self):
        by={}
        for key,rec in self.index.items():self.assertNotIn(rec['sha256'],by,key+' duplicates '+by.get(rec['sha256'],''));by[rec['sha256']]=key

    def test_new_country_cards_are_pinned_and_opt_in(self):
        countries={a for a,_ in self.EXPECTED}
        for key,rec in self.index.items():
            archive,leaf=key.split('/')
            if archive not in countries:continue
            self.assertRegex(rec['sha256'],'^[0-9a-f]{64}$');self.assertTrue(leaf.endswith('.dds'))
            self.assertEqual(rec['kind'],'spectator' if rec['category']=='spectator' else 'tree')
            self.assertNotIn((archive,leaf[:-4]),patcher.TREE_CANDIDATES|patcher.CROSSED_CANDIDATES)


class GreeceIndexTests(unittest.TestCase):
    def test_greece_tre_sources_are_hash_pinned_and_opt_in(self):
        index=json.loads((HERE/'source-index.json').read_text())
        gre={k:v for k,v in index.items() if k.startswith(('grehit.bfl/','grelot.bfl/')) and k.split('/')[1].startswith('tre_')}
        self.assertEqual(len(gre),45)
        for key,rec in gre.items():
            self.assertRegex(rec['sha256'],'^[0-9a-f]{64}$')
            self.assertTrue(key.split('/')[1].startswith('tre_') and key.endswith('.dds'))
            self.assertIn(rec['category'],('individual-tree','cliff-card','hedge-card','multi-tree-atlas'))
        # Cliff/rock cards are pinned for identity only and never converted as trees.
        self.assertTrue(all(v['category']=='cliff-card' for k,v in gre.items() if '/tre_fal' in k))
        # Box-like hedge/strip cards (fr*, s1_b/c/z) are held: pinned, never converted.
        held={k for k,v in gre.items() if v['category']=='hedge-card'}
        self.assertEqual({k.split('/')[1][:-4] for k in held},{'tre_fra','tre_frb','tre_frc','tre_frz','tre_s1_a','tre_s1_b','tre_s1_c','tre_s1_z'})
        # Two-tree atlases drawn through sub-rectangle UVs in temp.obj: never one crown.
        self.assertEqual({k.split('/')[1][:-4] for k,v in gre.items() if v['category']=='multi-tree-atlas'},{'tre_40','tre_sp2'})
        # No Greece mapping joins the reviewed default/crossed sets: Greece trees are --all-trees only.
        self.assertFalse([1 for a,_ in list(patcher.TREE_CANDIDATES)+list(patcher.CROSSED_CANDIDATES) if a.startswith('gre')])


class SolidCrownTests(unittest.TestCase):
    """Hollow-crown fix: the adaptive shell must be a closed outer volume with a
    nested inner core, so alpha holes show foliage, not sky through the crown."""
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = Path(self.tmp.name)
        self.input = self.base / 'game'
        self.input.mkdir()
        self.script = self.base / 'convert.py'
        shutil.copy(HERE / 'convert.py', self.script)
        self.output = self.base / 'private' / 'scenery-pack'
        self.raw = dds()
        self.index = {}
        categories = ['individual-tree', 'spectator', 'forest-strip', 'shadow-mask']
        for name, category in zip(['frahit', 'fralot', 'finhit', 'finlot'], categories):
            leaf = ('tre_md1' if category=='individual-tree' else name) + '.dds'
            (self.input / (name + '.bfl')).write_bytes(bfl([(leaf, self.raw)]))
            self.index[name + '.bfl/' + leaf] = {
                'sha256': hashlib.sha256(self.raw).hexdigest(),
                'width': 32, 'height': 32,
                'category': category, 'kind': 'tree' if category != 'spectator' else 'spectator'
            }
        self.script.with_name('source-index.json').write_text(json.dumps(self.index))

    def tearDown(self):
        self.tmp.cleanup()

    def test_crown_shell_closed_with_inner_core(self):
        run = subprocess.run([sys.executable, str(self.script), '--input-dir', str(self.input),
                              '--output-dir', str(self.output)], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        obj = next(self.output.glob('trees/*/*/tree.obj'))
        verts, faces = [], []
        material = None
        for line in obj.read_text().splitlines():
            f = line.split()
            if not f: continue
            if f[0] == 'v': verts.append(tuple(round(float(x), 6) for x in f[1:4]))
            elif f[0] == 'usemtl': material = f[1]
            elif f[0] == 'f' and material in ('crown', 'core', 'cap'):
                faces.append(tuple(int(x.split('/')[0]) - 1 for x in f[1:4]))
        import numpy as np
        from collections import Counter
        pos = lambda i: verts[i]
        P = np.array([pos(i) for f_ in faces for i in f_])
        cx, cz = float(P[:, 0].mean()), float(P[:, 2].mean())
        rmax = max(((v[0]-cx)**2 + (v[2]-cz)**2) ** .5 for v in verts)
        inward = 0
        edges = Counter()
        for a, b, c in faces:
            pa, pb, pc = np.array(pos(a)), np.array(pos(b)), np.array(pos(c))
            n = np.cross(pb - pa, pc - pa)
            cen = (pa + pb + pc) / 3
            radial = np.array([cen[0] - cx, 0.0, cen[2] - cz])
            if np.linalg.norm(n) > 1e-12 and n @ radial < -1e-12:
                inward += 1
            for e in ((a, b), (b, c), (c, a)):
                edges[tuple(sorted((pos(e[0]), pos(e[1]))))] += 1
        self.assertTrue(inward > 0, 'no inner core: crown has no inward-facing shell')
        boundary = [(e, ((e[0][0]+e[1][0])/2 - cx, (e[0][2]+e[1][2])/2 - cz))
                    for e, n in edges.items() if n != 2]
        outer_open = [e for e, (ex, ez) in boundary if (ex*ex + ez*ez) ** .5 > 0.8 * rmax]
        self.assertEqual(outer_open, [],
                         'outer crown shell is open (hollow): %d boundary edges at the outer radius' % len(outer_open))

    def test_shell_normals_follow_face_winding(self):
        import numpy as np

        root = self.base
        source = root / 'source.dds'
        source.write_bytes(self.raw)
        old_root = patcher.root
        try:
            patcher.root = root
            for adaptive in (False, True):
                rel = Path(f'tree-{adaptive}')
                patcher.tree({'path': source, 'texture': 'tre_md1.dds'}, rel,
                             adaptive=adaptive)
                positions, normals = [], []
                counts = {'crown': 0, 'core': 0}
                material = None
                for line in (root / rel / 'tree.obj').read_text().splitlines():
                    tag, *values = line.split()
                    if tag == 'v':
                        positions.append(np.array(values, dtype=float))
                    elif tag == 'vn':
                        normals.append(np.array(values, dtype=float))
                    elif tag == 'usemtl':
                        material = values[0]
                    elif tag == 'f' and material in counts:
                        refs = [[int(k) - 1 for k in ref.split('/')] for ref in values]
                        a, b, c = (positions[v] for v, _, _ in refs)
                        expected = np.cross(b - a, c - a)
                        expected /= max(np.linalg.norm(expected), 1e-12)
                        for _, _, n in refs:
                            np.testing.assert_allclose(normals[n], expected, atol=3e-6, rtol=0)
                        counts[material] += 1
                self.assertGreater(counts['crown'], 0)
                self.assertEqual(counts['crown'], counts['core'])
        finally:
            patcher.root = old_root

    def test_inner_core_shades_darker_by_texture(self):
        # The renderer disables lighting for scenery packs (SceneryPack.cpp State: SetLighting FALSE),
        # so reversed normals cannot darken the core; the depth cue must come from darker texels.
        run = subprocess.run([sys.executable, str(self.script), '--input-dir', str(self.input),
                              '--output-dir', str(self.output)], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        obj = next(self.output.glob('trees/*/*/tree.obj'))
        self.assertIn('usemtl core', obj.read_text(), 'inner core faces need their own material')
        self.assertIn('map_Kd core.tga', obj.with_name('tree.mtl').read_text())
        import numpy as np
        crown = np.array(Image.open(obj.with_name('crown.tga')).convert('RGBA')).astype(float)
        core = np.array(Image.open(obj.with_name('core.tga')).convert('RGBA')).astype(float)
        opaque = crown[:, :, 3] >= 128
        self.assertEqual(crown.shape, core.shape)
        self.assertTrue((core[:, :, 3] == crown[:, :, 3]).all(), 'core alpha must match the crown atlas')
        self.assertLess(core[:, :, :3][opaque].mean(), crown[:, :, :3][opaque].mean() * 0.75,
                        'core texels must be visibly darker than the crown')


def synthetic_card(kind):
    """Alpha silhouettes standing in for the species shapes, no game art."""
    w, h = (128, 256) if kind in ('conifer', 'columnar') else (256, 256)
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    leaf, bark = (40, 150, 60, 255), (90, 60, 30, 255)
    if kind == 'conifer':
        d.polygon([(64, 8), (8, 200), (120, 200)], fill=leaf); d.rectangle((60, 200, 68, 250), fill=bark)
    elif kind == 'columnar':
        d.ellipse((44, 10, 84, 200), fill=leaf); d.rectangle((60, 196, 68, 250), fill=bark)
    elif kind == 'umbrella':
        d.ellipse((8, 20, 248, 90), fill=leaf); d.rectangle((120, 86, 136, 250), fill=bark)
    elif kind in ('open', 'round'):
        d.ellipse((30, 10, 226, 190), fill=leaf); d.rectangle((120, 186, 136, 250), fill=bark)
        if kind == 'open':
            d.ellipse((96, 60, 160, 124), fill=(0, 0, 0, 0))  # one gap wider than a clump
            for x in range(50, 210, 28):
                for y in range(30, 170, 28):
                    d.ellipse((x, y, x + 8, y + 8), fill=(0, 0, 0, 0))
    elif kind == 'radial':
        d.polygon([(8, 10), (248, 10), (158, 250), (98, 250)], fill=leaf)
    # Deterministic texture detail so clump tiles are not uniform.
    px = im.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a: px[x, y] = (r, (g + 37 * ((x * 7 + y * 13) % 5)) % 256, b, a)
    return im


def front_texels(folder):
    """Every opaque texel of the generated tree, projected to the source canvas from the front (yaw 0)."""
    import numpy as np
    obj = (folder / 'tree.obj').read_text().splitlines()
    w, h = map(int, obj[0].split()[2:4])
    maps = {}
    for line in (folder / 'tree.mtl').read_text().splitlines():
        t = line.split()
        if t and t[0] == 'newmtl': name = t[1]
        if t and t[0] == 'map_Kd': maps[name] = np.array(Image.open(folder / t[1]).convert('RGBA'))
    vs, vts, mat, out = [], [], None, []
    g = np.linspace(0, 1, 48); b1, b2 = np.meshgrid(g, g); keep = b1 + b2 <= 1; b1, b2 = b1[keep], b2[keep]; b0 = 1 - b1 - b2
    for line in obj:
        t = line.split()
        if not t: continue
        if t[0] == 'v': vs.append([float(x) for x in t[1:4]])
        elif t[0] == 'vt': vts.append([float(x) for x in t[1:3]])
        elif t[0] == 'usemtl': mat = t[1]
        elif t[0] == 'f':
            ids = [[int(k) - 1 for k in c.split('/')] for c in t[1:4]]
            P = np.array([vs[i[0]] for i in ids]); T = np.array([vts[i[1]] for i in ids]); tex = maps[mat]
            if abs((P[1, 0] - P[0, 0]) * (P[2, 1] - P[0, 1]) - (P[2, 0] - P[0, 0]) * (P[1, 1] - P[0, 1])) < 1e-9:
                continue  # edge-on from the front: draws nothing
            uv = b0[:, None] * T[0] + b1[:, None] * T[1] + b2[:, None] * T[2]
            th, tw = tex.shape[:2]
            a = tex[np.clip(((1 - uv[:, 1]) * th).astype(int), 0, th - 1), np.clip((uv[:, 0] * tw).astype(int), 0, tw - 1), 3]
            xyz = b0[:, None] * P[0] + b1[:, None] * P[1] + b2[:, None] * P[2]
            out.append(xyz[a >= 128])
    xyz = np.concatenate(out)
    return w, h, xyz[:, 0] * h + w / 2, (1 - xyz[:, 1]) * h, xyz


class VolumeTreeTests(unittest.TestCase):
    """ROADMAP vegetation item 4: dense --all-trees crowns read as the species from every angle instead of
    one rounded shell (pillars for narrow pines and eucalypts, closed blobs for palms)."""
    def setUp(self):
        self.base = Path(tempfile.mkdtemp()); self.oldroot = getattr(patcher, 'root', None)
        patcher.root = self.base / 'out'; patcher.root.mkdir()

    def tearDown(self):
        patcher.root = self.oldroot; shutil.rmtree(self.base)

    def build(self, kind, name=None):
        im = synthetic_card(kind); name = name or kind
        src = self.base / (name + '.dds'); im.save(src, format='PNG')
        rel = patcher.volume_tree({'path': str(src), 'archive': 'kenhit.bfl', 'texture': name + '.dds'}, Path('trees') / name, source=im)
        return im, (patcher.root / rel).parent

    def test_silhouette_picks_the_species_volume(self):
        import numpy as np
        for kind in ('conifer', 'columnar', 'umbrella', 'open', 'round', 'radial'):
            alpha = np.array(synthetic_card(kind))[:, :, 3]
            self.assertEqual(patcher.shape_class(patcher.silhouette_metrics(alpha)), kind, kind)
        strip = np.zeros((128, 256), np.uint8); strip[20:128, 4:252] = 255  # ground-reaching shrub row
        self.assertNotEqual(patcher.shape_class(patcher.silhouette_metrics(strip)), 'radial')

    def test_front_never_wider_than_the_card_and_gaps_stay_open(self):
        import numpy as np
        for kind in ('conifer', 'columnar', 'umbrella', 'open', 'round', 'radial'):
            im, folder = self.build(kind)
            alpha = np.array(im)[:, :, 3] >= 128
            w, h, px, py, _ = front_texels(folder)
            rows = np.clip(py.astype(int), 0, h - 1)
            lo = np.array([r.argmax() if r.any() else w for r in alpha]); hi = np.array([w - r[::-1].argmax() if r.any() else 0 for r in alpha])
            tol = 0.04 * w
            outside = ((px < lo[rows] - tol) | (px > hi[rows] + tol)).mean()
            self.assertLess(outside, 0.002, f'{kind}: {outside:.2%} of front texels lie outside the card row envelope')
            cols = np.where(alpha.any(0))[0]
            self.assertGreaterEqual(px.min(), cols.min() - tol, kind); self.assertLessEqual(px.max(), cols.max() + 1 + tol, kind)
            if kind == 'open':  # the 64 px gap is wider than a clump: it stays open from the front
                inside = (np.hypot(px - 128, py - 92) < 20).mean()
                self.assertLess(inside, 0.0005, f'gap filled: {inside:.3%}')

    def test_depth_follows_width_per_class(self):
        import numpy as np
        spans = {}
        for kind in ('conifer', 'columnar', 'umbrella', 'round', 'radial'):
            _, folder = self.build(kind)
            _, _, _, _, xyz = front_texels(folder)
            crown = xyz[xyz[:, 1] > np.percentile(xyz[:, 1], 40)]
            xs, zs = np.ptp(crown[:, 0]), np.ptp(crown[:, 2])
            spans[kind] = zs / xs
            self.assertLessEqual(zs, xs * 1.1, f'{kind}: deeper than wide')
            self.assertGreaterEqual(zs, xs * 0.6, f'{kind}: flat from the side, not a volume')
        recipe = json.loads((folder / 'recipe.json').read_text())
        self.assertEqual(recipe['class'], 'radial'); self.assertEqual(recipe['clumps'], 0)

    def test_volume_is_deterministic_and_bounded(self):
        _, first = self.build('round', 'a'); _, second = self.build('round', 'b')
        for leaf in ('tree.obj', 'tree.mtl', 'crossed.tga', 'clumps.tga'):
            self.assertEqual((first / leaf).read_bytes(), (second / leaf).read_bytes(), leaf)
        recipe = json.loads((first / 'recipe.json').read_text())
        self.assertLessEqual(recipe['triangles'], 600)
        self.assertGreater(recipe['clumps'], 10)
        for stale in ('crown.tga', 'core.tga', 'cap.tga', 'trunk.tga'):
            self.assertFalse((first / stale).exists(), stale)
        clumps = Image.open(first / 'clumps.tga')
        self.assertLessEqual(clumps.width * clumps.height, 1024 * 1024)

    def test_card_texture_uses_the_ringing_free_integer_upscale(self):
        # "Spotted" crowns: Lanczos rings at leaf edges and the alpha test turns the ringing into specks and pinholes.
        import numpy as np
        spec_ = importlib.util.spec_from_file_location('integer_filter', HERE / 'integer_filter.py')
        filt = importlib.util.module_from_spec(spec_); spec_.loader.exec_module(filt)
        im, folder = self.build('open')
        expected = filt.levels(filt.levels(im)[0])[0]
        self.assertEqual(Image.open(folder / 'crossed.tga').convert('RGBA').tobytes(), expected.tobytes())

    def test_clump_tiles_have_no_straight_cut_edges(self):
        import numpy as np
        _, folder = self.build('round')
        atlas = np.array(Image.open(folder / 'clumps.tga'))[:, :, 3] >= 128
        # A rectangular cut leaves long straight opaque runs along a tile border; the organic mask never does.
        runs = 0
        for row in atlas:
            d = np.diff(np.concatenate([[0], row.astype(int), [0]])); s = np.where(d == 1)[0]; e = np.where(d == -1)[0]
            runs = max(runs, int((e - s).max()) if len(s) else 0)
        transitions = np.abs(np.diff(atlas.astype(int), axis=0)).sum(1)
        self.assertLess(transitions.max(), 0.5 * atlas.shape[1], 'a straight horizontal cut edge spans the tiles')


class CrownCapUV(unittest.TestCase):
    def setUp(self):
        self.base = Path(tempfile.mkdtemp())

    def tearDown(self):
        shutil.rmtree(self.base)

    def test_cap_uvs_have_area_and_share_planar_coordinates(self):
        # Olli 2026-11-18: "these trees look like a swirl from below". The cap fan gave every
        # vertex the same texture row (center (0,v), ring (theta,v)): the underside sampled one
        # atlas line swept radially. Cap triangles must have 2D UV area and agree at shared points.
        oldroot = getattr(patcher, 'root', None)
        try:
            patcher.root = self.base / 'out'; patcher.root.mkdir()
            src = self.base / 'tre_cap.dds'
            im = Image.new('RGBA', (128, 128), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
            d.ellipse((8, 4, 120, 100), fill=(40, 160, 60, 255))
            d.rectangle((58, 80, 70, 127), fill=(90, 60, 30, 255))
            im.save(src)
            rel = patcher.tree({'path': str(src), 'archive': 'finhit.bfl', 'texture': 'tre_cap.dds'}, Path('trees/tre_cap'), adaptive=True)
            self.assertIn('map_Kd cap.tga',(patcher.root/rel).with_name('tree.mtl').read_text())
            cut=round(im.height*patcher.crown_profile(__import__('numpy').array(im)[:,:,3])[0])
            expected=im.crop((im.width//4,cut//4,3*im.width//4,3*cut//4)).resize((256,256),Image.Resampling.LANCZOS)
            self.assertEqual(Image.open((patcher.root/rel).with_name('cap.tga')).tobytes(),expected.tobytes())
            vs, vts, mat, caps, bad = [], [], None, 0, 0
            shared={}
            for line in (patcher.root / rel).read_text().splitlines():
                t = line.split()
                if not t: continue
                if t[0] == 'v': vs.append(tuple(float(x) for x in t[1:4]))
                elif t[0] == 'vt': vts.append(tuple(float(x) for x in t[1:3]))
                elif t[0] == 'usemtl': mat = t[1]
                elif t[0] == 'f' and mat in ('crown','cap'):
                    idx = [int(k.split('/')[0]) - 1 for k in t[1:4]]
                    if len({round(vs[i][1], 6) for i in idx}) == 1:  # flat crown face = cap fan
                        caps += 1
                        uv=[vts[i] for i in idx]
                        area=abs((uv[1][0]-uv[0][0])*(uv[2][1]-uv[0][1])-(uv[1][1]-uv[0][1])*(uv[2][0]-uv[0][0]))
                        if area < 0.001: bad += 1
                        for i in idx:
                            key=tuple(round(x,6) for x in vs[i]); value=vts[i]
                            if key in shared: self.assertEqual(shared[key],value,'cap UVs disagree at a shared point')
                            shared[key]=value
            self.assertGreater(caps, 0)
            self.assertEqual(bad, 0, f"{bad}/{caps} cap triangles sample a single atlas row (swirl from below)")
        finally:
            patcher.root = oldroot

if __name__ == '__main__':
    unittest.main()

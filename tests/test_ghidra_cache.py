"""Ghidra cache: packing, integrity and save/restore against a local bare repository (Ghidra stubbed)."""
import contextlib
import io
import os
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

SCRIPTS = Path(__file__).resolve().parents[1] / 'tools/ghidra'
sys.path.insert(0, str(SCRIPTS))
import cache  # noqa: E402

INFO = {'ghidra_version': '11.4.2', 'mn103_commit': 'a' * 40, 'sla_sha256': 'b' * 64}
CHECK = {'executable_sha256': 'c' * 64, 'language': 'MN103:LE:32:AM33-2', 'function_count': 7,
         'instruction_count': 70, 'block_count': 11, 'symbol_count': 99}


class Workspace:
    """A throwaway ROOT with a fake project, a bare 'private' remote and stubbed Ghidra."""

    def __init__(self, check=CHECK):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.remote = self.root / 'remote.git'
        subprocess.run(['git', 'init', '-q', '--bare', self.remote], check=True)
        self.config = dict(cache.CONFIG['targets']['E148-1100'], name='E148-1100', recipe_files=[])
        self.config.update(out_dir=self.root / 'generated/ghidra', annotations='journal.json',
                           journal_path=self.root / 'journal.json')
        self.config['project_dir'] = self.config['out_dir'] / 'projects'
        self.config['gpr'] = self.config['project_dir'] / 'E148-1100.gpr'
        self.config['manifest_path'] = self.config['out_dir'] / 'cache-manifest.json'
        self.check = check
        self.patches = [mock.patch.object(cache, 'ROOT', self.root),
                        mock.patch.object(cache, 'REMOTE', str(self.remote)),
                        mock.patch.object(cache, 'PART_BYTES', 4096),
                        mock.patch.object(cache, 'ensure_toolchain', lambda: None),
                        mock.patch.object(cache, 'toolchain_info', lambda: dict(INFO)),
                        mock.patch.object(cache, 'project_check', lambda config: dict(self.check))]

    def __enter__(self):
        for patch in self.patches:
            patch.start()
        subprocess.run(['git', 'init', '-q', self.root], check=True)
        subprocess.run(['git', '-C', self.root, '-c', 'user.name=t', '-c', 'user.email=t@invalid',
                        'commit', '-q', '--allow-empty', '-m', 'root'], check=True)
        return self

    def __exit__(self, *exc):
        for patch in self.patches:
            patch.stop()
        self.tmp.cleanup()

    def make_project(self, payload=None):
        project = self.config['project_dir'] / 'E148-1100.rep'
        project.mkdir(parents=True)
        self.config['gpr'].write_text('gpr')
        (project / 'db.bin').write_bytes(payload or os.urandom(20000))  # incompressible: several 4 KiB parts
        (self.config['out_dir'] / 'analysis-report.json').write_text('{}')
        fields = cache.compat_fields(self.config, INFO)
        cache.write_manifest(self.config, {'schema': cache.SCHEMA, 'compat': fields, 'source': 'fresh-analysis',
                                           'compat_key': cache.compat_key(fields), 'recipe_sha256': 'r'})

    def branches(self):
        out = subprocess.run(['git', '--git-dir', self.remote, 'for-each-ref', '--format=%(refname:short)'],
                             capture_output=True, text=True, check=True).stdout
        return sorted(out.split())


def quiet(function, *args):
    with contextlib.redirect_stderr(io.StringIO()):
        return function(*args)


class CacheTests(unittest.TestCase):
    def test_compat_key_depends_on_every_field(self):
        config = cache.target_config('E148-1100')
        base = cache.compat_key(cache.compat_fields(config, INFO))
        self.assertRegex(base, r'^[0-9a-f]{12}$')
        for field in ('ghidra_version', 'mn103_commit'):
            self.assertNotEqual(base, cache.compat_key(cache.compat_fields(config, dict(INFO, **{field: 'x'}))))
        # The compiled SLEIGH hash is recorded but does not split the cache.
        self.assertEqual(base, cache.compat_key(cache.compat_fields(config, dict(INFO, sla_sha256='z'))))

    def test_parts_round_trip(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(cache, 'PART_BYTES', 1000):
            writer = cache.PartWriter(Path(tmp))
            data = bytes(range(256)) * 17
            writer.write(data[:10])
            writer.write(data[10:])
            writer.close()
            self.assertEqual([p['bytes'] for p in writer.parts], [1000, 1000, 1000, 1000, 352])
            reader = cache.PartReader(Path(tmp) / p['file'] for p in writer.parts)
            self.assertEqual(io.BufferedReader(reader).read(), data)

    def test_save_then_restore(self):
        with Workspace() as ws:
            ws.make_project()
            self.assertEqual(quiet(cache.save, ws.config, 2), 0)
            key = cache.compat_key(cache.compat_fields(ws.config, INFO))
            self.assertEqual(ws.branches(), ['snapshots/E148-1100/%s/g0001' % key])
            original = (ws.config['project_dir'] / 'E148-1100.rep/db.bin').read_bytes()
            subprocess.run(['rm', '-rf', ws.config['out_dir']], check=True)
            self.assertEqual(quiet(cache.restore, ws.config), 0)
            self.assertEqual((ws.config['project_dir'] / 'E148-1100.rep/db.bin').read_bytes(), original)
            manifest = cache.read_manifest(ws.config)
            self.assertEqual(manifest['branch'], 'snapshots/E148-1100/%s/g0001' % key)
            self.assertEqual(manifest['check'], CHECK)
            self.assertFalse((ws.root / 'generated/ghidra-cache-download').exists())

    def test_generations_and_pruning(self):
        with Workspace() as ws:
            ws.make_project()
            for _ in range(3):
                quiet(cache.save, ws.config, 2)
            self.assertEqual([b.rsplit('/', 1)[1] for b in ws.branches()], ['g0002', 'g0003'])

    def test_incompatible_snapshot_is_not_restored(self):
        with Workspace() as ws:
            ws.make_project()
            quiet(cache.save, ws.config, 2)
            subprocess.run(['rm', '-rf', ws.config['out_dir']], check=True)
            with mock.patch.object(cache, 'toolchain_info', lambda: dict(INFO, ghidra_version='12.0')):
                self.assertEqual(quiet(cache.restore, ws.config), cache.NO_SNAPSHOT)
            self.assertFalse(ws.config['gpr'].exists())

    def test_corrupt_part_is_refused(self):
        with Workspace() as ws:
            ws.make_project()
            quiet(cache.save, ws.config, 2)
            branch = ws.branches()[0]
            work = ws.root / 'tamper'
            subprocess.run(['git', 'clone', '-q', '-b', branch, ws.remote, work], check=True)
            (work / 'part-001').write_bytes(b'\0' * 4096)
            subprocess.run(['git', '-C', work, '-c', 'user.name=t', '-c', 'user.email=t@invalid',
                            'commit', '-qam', 'tamper'], check=True)
            subprocess.run(['git', '-C', work, 'push', '-q', 'origin', branch], check=True)
            subprocess.run(['rm', '-rf', ws.config['out_dir']], check=True)
            with self.assertRaisesRegex(cache.CacheError, 'corrupt'):
                quiet(cache.restore, ws.config)
            self.assertFalse(ws.config['gpr'].exists())

    def test_project_mismatching_manifest_is_rejected(self):
        with Workspace() as ws:
            ws.make_project()
            quiet(cache.save, ws.config, 2)
            subprocess.run(['rm', '-rf', ws.config['out_dir']], check=True)
            ws.check = dict(CHECK, function_count=6)
            with self.assertRaisesRegex(cache.CacheError, 'does not match its manifest'):
                quiet(cache.restore, ws.config)
            self.assertFalse(ws.config['gpr'].exists())

    def test_annotate_replaces_same_address_and_kind(self):
        with Workspace() as ws:
            args = dict(function=None, label=None, comment=None, type='plate', note=None, no_apply=True)
            quiet(cache.cmd_annotate, ws.config, mock.Mock(address='0x60023818', **dict(args, function='malloc')))
            quiet(cache.cmd_annotate, ws.config, mock.Mock(address='0x60023818', **dict(args, function='malloc2')))
            quiet(cache.cmd_annotate, ws.config, mock.Mock(address='0x6002384a', **dict(args, comment='free?')))
            entries = json.loads(ws.config['journal_path'].read_text())['entries']
            self.assertEqual([(e['address'], e['kind'], e.get('name', e.get('text'))) for e in entries],
                             [('0x60023818', 'function', 'malloc2'), ('0x6002384a', 'plate', 'free?')])
            with self.assertRaises(cache.CacheError):
                cache.cmd_annotate(ws.config, mock.Mock(address='0x1', **dict(args, label='bad name')))

    def test_no_private_artefacts_are_tracked(self):
        """This repository is public: Ghidra projects, firmware images and indexes must never be committed."""
        tracked = subprocess.run(['git', '-C', cache.ROOT, 'ls-files'], capture_output=True, text=True,
                                 check=True).stdout.splitlines()
        private = [p for p in tracked if p.startswith('generated/') or Path(p).suffix.lower() in
                   ('.gpr', '.rep', '.gbf', '.idx', '.gzf') or '.rep/' in p or
                   Path(p).name in ('main.expanded.bin', 'cache-manifest.json')]
        self.assertEqual(private, [])

    def test_targets_are_well_formed(self):
        for name in cache.CONFIG['targets']:
            config = cache.target_config(name)
            self.assertRegex(config['stock_sha256'], r'^[0-9a-f]{64}$')
            for relative in config['recipe_files']:
                self.assertTrue((cache.ROOT / relative).is_file(), relative)
            self.assertTrue(config['annotations'].startswith('tools/ghidra/annotations/'))


if __name__ == '__main__':
    unittest.main()

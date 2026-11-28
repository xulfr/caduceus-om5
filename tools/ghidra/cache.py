#!/usr/bin/env python3
"""Persistent Ghidra analysis cache for cloud and local sessions.

    python3 tools/ghidra/cache.py status            what is local / in the private cache
    python3 tools/ghidra/cache.py ensure            restore, or analyse afresh only if no compatible snapshot
    python3 tools/ghidra/cache.py restore [--background]
    python3 tools/ghidra/cache.py analyse [--force]
    python3 tools/ghidra/cache.py annotate ADDRESS --function NAME | --label NAME | --comment TEXT [--type eol]
    python3 tools/ghidra/cache.py save              upload the current project as a new snapshot generation
    python3 tools/ghidra/cache.py toolchain         install Ghidra, JDK and MN103 into generated/runtime

Snapshots live ONLY in the private repository xulfr/caduceus-ghidra-cache (override with
OM5_GHIDRA_CACHE_REMOTE), one branch per generation:
    snapshots/<target>/<compat-key>/g<NNNN>
The compat key hashes the target, stock SHA-256, Ghidra version and MN103 module commit; a snapshot is only
restored when all of them match. Each snapshot carries a manifest with the SHA-256 of every part, and the
restored project is reopened read-only and compared with the manifest (program SHA-256, language, function,
instruction and symbol counts) before use. Ghidra projects contain OM's firmware: never copy them anywhere
public. The annotation journal (addresses, names, comments) is public research and lives in this repository."""
import argparse
import datetime
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import time

try:
    import fcntl
except ImportError:  # Windows: no cross-process lock
    fcntl = None

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CONFIG = json.loads((HERE / 'cache_targets.json').read_text(encoding='utf-8'))
TOOLCHAIN = CONFIG['toolchain']
RUNTIME = ROOT / 'generated/runtime'
REMOTE = os.environ.get('OM5_GHIDRA_CACHE_REMOTE', 'https://github.com/xulfr/caduceus-ghidra-cache')
SCHEMA = 'om5-ghidra-cache/1'
JOURNAL_SCHEMA = 'om5-ghidra-annotations/1'
PART_BYTES = 95 * 1024 * 1024
SNAPSHOT_ENTRIES = ('projects', 'immediates.idx', 'immediates.idx.json', 'analysis-report.json', 'symbols.json', 'space-map.json')
NO_SNAPSHOT = 3
NAME = re.compile(r'^[A-Za-z_][\w.]*$')
COMMENT_TYPES = ('plate', 'pre', 'post', 'eol', 'repeatable')


class CacheError(Exception):
    pass


def log(message):
    print('ghidra-cache: ' + message, file=sys.stderr, flush=True)


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as handle:
        for block in iter(lambda: handle.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def target_config(name):
    if name not in CONFIG['targets']:
        raise CacheError('unknown target %s; known: %s' % (name, ', '.join(sorted(CONFIG['targets']))))
    config = dict(CONFIG['targets'][name])
    config['name'] = name
    config['out_dir'] = ROOT / config['out']
    config['project_dir'] = config['out_dir'] / 'projects'
    config['gpr'] = config['project_dir'] / (config['project'] + '.gpr')
    config['manifest_path'] = config['out_dir'] / 'cache-manifest.json'
    config['journal_path'] = ROOT / config['annotations']
    return config


# ---------------------------------------------------------------- toolchain

def ghidra_home():
    return Path(os.environ.get('GHIDRA_HOME') or RUNTIME / TOOLCHAIN['ghidra_dir'])


def java_home():
    configured = os.environ.get('JAVA_HOME')
    local = RUNTIME / TOOLCHAIN['jdk_dir']
    return local if local.is_dir() or not configured else Path(configured)


def headless_executable():
    return ghidra_home() / 'support' / ('analyzeHeadless.bat' if sys.platform == 'win32' else 'analyzeHeadless')


def sla_path():
    return ghidra_home() / 'Ghidra/Processors/MN103/data/languages/mn103.sla'


def toolchain_marker():
    return ghidra_home() / 'om5-toolchain.json'


def toolchain_present():
    return headless_executable().is_file() and sla_path().is_file() and toolchain_marker().is_file()


def ghidra_version():
    properties = ghidra_home() / 'Ghidra/application.properties'
    for line in properties.read_text(encoding='utf-8').splitlines():
        if line.startswith('application.version='):
            return line.split('=', 1)[1].strip()
    raise CacheError('Ghidra version not found in ' + str(properties))


def toolchain_info():
    if not toolchain_present():
        raise CacheError('Ghidra toolchain missing; run: python3 tools/ghidra/cache.py toolchain')
    marker = json.loads(toolchain_marker().read_text(encoding='utf-8'))
    return {'ghidra_version': ghidra_version(), 'mn103_commit': marker['mn103_commit'],
            'sla_sha256': sha256_file(sla_path())}


def run(command, **kwargs):
    kwargs.setdefault('check', True)
    return subprocess.run([str(c) for c in command], **kwargs)


def download(url, path, expected):
    if path.is_file() and sha256_file(path) == expected:
        return
    log('downloading ' + url)
    run(['curl', '-fsSL', '--retry', '3', '-o', path, url])
    actual = sha256_file(path)
    if actual != expected:
        path.unlink()
        raise CacheError('checksum mismatch for %s: %s' % (url, actual))


def ensure_toolchain():
    """Install the pinned public toolchain under generated/runtime (Linux x86-64). About one minute."""
    if toolchain_present():
        return
    if sys.platform != 'linux':
        raise CacheError('automatic toolchain install is Linux-only; follow tools/ghidra/README.md')
    if os.environ.get('GHIDRA_HOME') and Path(os.environ['GHIDRA_HOME']) != RUNTIME / TOOLCHAIN['ghidra_dir']:
        raise CacheError('GHIDRA_HOME points elsewhere and lacks om5-toolchain.json; install per README')
    RUNTIME.mkdir(parents=True, exist_ok=True)
    jdk_archive = RUNTIME / TOOLCHAIN['jdk_url'].rsplit('/', 1)[1]
    ghidra_archive = RUNTIME / TOOLCHAIN['ghidra_url'].rsplit('/', 1)[1]
    download(TOOLCHAIN['jdk_url'], jdk_archive, TOOLCHAIN['jdk_sha256'])
    download(TOOLCHAIN['ghidra_url'], ghidra_archive, TOOLCHAIN['ghidra_sha256'])
    if not (RUNTIME / TOOLCHAIN['jdk_dir']).is_dir():
        run(['tar', '-xf', jdk_archive, '-C', RUNTIME])
    home = RUNTIME / TOOLCHAIN['ghidra_dir']
    if not home.is_dir():
        run(['unzip', '-q', ghidra_archive, '-d', RUNTIME])  # unzip keeps executable bits
    module = ROOT / 'generated/ghidra-mn103'
    if not (module / '.git').is_dir():
        run(['git', 'clone', '-q', TOOLCHAIN['mn103_url'], module])
    run(['git', '-C', module, 'fetch', '-q', 'origin', TOOLCHAIN['mn103_commit']], check=False)
    run(['git', '-C', module, 'checkout', '-q', '--detach', TOOLCHAIN['mn103_commit']])
    processor = home / 'Ghidra/Processors/MN103'
    if processor.exists():
        shutil.rmtree(processor)
    shutil.copytree(module / 'MN103', processor)
    env = dict(os.environ, JAVA_HOME=str(RUNTIME / TOOLCHAIN['jdk_dir']))
    with open(ROOT / 'generated/sleigh.log', 'w', encoding='utf-8') as handle:
        run([home / 'support/sleigh', processor / 'data/languages/mn103.slaspec'], env=env,
            stdout=handle, stderr=subprocess.STDOUT)
    (home / 'om5-toolchain.json').write_text(json.dumps(
        {'mn103_commit': TOOLCHAIN['mn103_commit'], 'ghidra_sha256': TOOLCHAIN['ghidra_sha256'],
         'jdk_sha256': TOOLCHAIN['jdk_sha256']}, indent=2) + '\n', encoding='utf-8')
    log('toolchain installed in ' + str(RUNTIME))


def ensure_atlas():
    atlas = ROOT / 'generated/atlas'
    if not (atlas / '.git').is_dir():
        run(['git', 'clone', '-q', TOOLCHAIN['atlas_url'], atlas])
    head = run(['git', '-C', atlas, 'rev-parse', 'HEAD'], capture_output=True, text=True).stdout.strip()
    if head != TOOLCHAIN['atlas_commit']:
        # The pinned commit is not on a branch; fetch it by SHA.
        run(['git', '-C', atlas, 'fetch', '-q', 'origin', TOOLCHAIN['atlas_commit']])
        run(['git', '-C', atlas, 'checkout', '-q', '--detach', TOOLCHAIN['atlas_commit']])
    return atlas


# ---------------------------------------------------------------- fingerprints

def compat_fields(config, info):
    return {'schema': SCHEMA, 'target': config['name'], 'stock_sha256': config['stock_sha256'],
            'ghidra_version': info['ghidra_version'], 'mn103_commit': info['mn103_commit']}


def compat_key(fields):
    return sha256_bytes(json.dumps(fields, sort_keys=True).encode())[:12]


def recipe_fingerprint(config):
    digest = hashlib.sha256(TOOLCHAIN['atlas_commit'].encode())
    for relative in config['recipe_files']:
        digest.update(relative.encode() + b'\0' + (ROOT / relative).read_bytes() + b'\0')
    return digest.hexdigest()


def load_journal(config):
    if config['journal_path'].is_file():
        return json.loads(config['journal_path'].read_text(encoding='utf-8'))
    return {'schema': JOURNAL_SCHEMA, 'target': config['name'], 'entries': []}


def journal_sha(config):
    path = config['journal_path']
    return sha256_file(path) if path.is_file() else None


# ---------------------------------------------------------------- local state

class Lock:
    def __init__(self):
        self.path = ROOT / 'generated/ghidra-cache.lock'
        self.handle = None

    def __enter__(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.handle = open(self.path, 'w')
        if fcntl:
            fcntl.flock(self.handle, fcntl.LOCK_EX)  # waits for a background restore
        return self

    def __exit__(self, *exc):
        if fcntl:
            fcntl.flock(self.handle, fcntl.LOCK_UN)
        self.handle.close()


def read_manifest(config):
    path = config['manifest_path']
    return json.loads(path.read_text(encoding='utf-8')) if path.is_file() else None


def write_manifest(config, manifest):
    config['manifest_path'].write_text(json.dumps(manifest, indent=2, sort_keys=True) + '\n', encoding='utf-8')


def project_open(config):
    return any(config['project_dir'].glob(config['project'] + '.lock*'))


def ghidra(config, scripts, read_only=True, label='cache'):
    """Run analyzeHeadless on the saved program; return its output."""
    command = [headless_executable(), config['project_dir'], config['project'], '-process', config['program'],
               '-noanalysis', '-scriptPath', HERE]
    if read_only:
        command.append('-readOnly')
    for script in scripts:
        command.extend(['-postScript'] + list(script))
    logs = config['out_dir'] / 'query-logs'
    logs.mkdir(parents=True, exist_ok=True)
    path = logs / ('%s-%s-%d.log' % (datetime.datetime.now().strftime('%Y%m%d-%H%M%S'), label, os.getpid()))
    env = dict(os.environ, JAVA_HOME=str(java_home()))
    with open(path, 'w', encoding='utf-8') as handle:
        result = run(command, env=env, stdout=handle, stderr=subprocess.STDOUT, check=False)
    output = path.read_text(encoding='utf-8', errors='replace')
    if result.returncode:
        raise CacheError('Ghidra exited %d; see %s' % (result.returncode, path))
    return output, path


def marker_json(output, marker, path):
    for line in output.splitlines():
        index = line.find(marker + ' {')
        if index >= 0:
            return json.JSONDecoder().raw_decode(line[index + len(marker) + 1:])[0]
    raise CacheError('%s missing from Ghidra output; see %s' % (marker, path))


def project_check(config):
    output, path = ghidra(config, [('cache_check.py',)], label='check')
    return marker_json(output, 'OM5_CACHE_CHECK', path)


def apply_annotations(config, manifest=None):
    """Replay the journal if it changed since the project last saw it. Returns the manifest."""
    manifest = manifest if manifest is not None else (read_manifest(config) or {})
    current = journal_sha(config)
    if current is None or manifest.get('annotations_sha256') == current:
        return manifest
    if not load_journal(config)['entries']:
        manifest['annotations_sha256'] = current
        return manifest
    if project_open(config):
        raise CacheError('project is open in another Ghidra process; close it before applying annotations')
    output, path = ghidra(config, [('apply_annotations.py', config['journal_path'])], read_only=False,
                          label='annotate')
    result = marker_json(output, 'OM5_ANNOTATIONS', path)
    for failure in result['failed']:
        log('annotation not applied: %(kind)s %(address)s: %(error)s' % failure)
    log('annotations applied: %d (functions now %d)' % (result['applied'], result['function_count']))
    manifest['annotations_sha256'] = current
    manifest['check'] = project_check(config)
    if config['manifest_path'].parent.is_dir():
        write_manifest(config, manifest)
    return manifest


# ---------------------------------------------------------------- remote

def git(*args, **kwargs):
    return run(['git'] + list(args), **kwargs)


def remote_snapshots(config):
    prefix = 'refs/heads/snapshots/%s/' % config['name']
    result = git('ls-remote', REMOTE, prefix + '*', capture_output=True, text=True, check=False)
    if result.returncode:
        raise CacheError('private cache %s unreachable (attach it to the session or check credentials): %s'
                         % (REMOTE, result.stderr.strip().splitlines()[-1:] or ''))
    snapshots = []
    for line in result.stdout.splitlines():
        sha, ref = line.split('\t')
        match = re.fullmatch(re.escape(prefix) + r'([0-9a-f]{12})/g(\d{4})', ref)
        if match:
            snapshots.append({'ref': ref, 'branch': ref[len('refs/heads/'):], 'commit': sha,
                              'compat_key': match.group(1), 'generation': int(match.group(2))})
    return sorted(snapshots, key=lambda s: s['generation'], reverse=True)


def fetch_branch(ref, into):
    if into.exists():
        shutil.rmtree(into)
    into.mkdir(parents=True)
    git('init', '-q', into)
    git('-C', into, 'fetch', '-q', '--depth', '1', REMOTE, ref)
    git('-C', into, '-c', 'advice.detachedHead=false', 'checkout', '-q', 'FETCH_HEAD')


class PartWriter(io.RawIOBase):
    """Write a stream as numbered files of at most PART_BYTES (GitHub refuses files over 100 MB)."""

    def __init__(self, directory):
        self.directory, self.parts, self.handle, self.size = directory, [], None, 0
        self.total = hashlib.sha256()

    def writable(self):
        return True

    def write(self, data):
        view, written = memoryview(data), 0
        while written < len(view):
            if self.handle is None or self.size == PART_BYTES:
                self._next()
            chunk = view[written:written + PART_BYTES - self.size]
            self.handle.write(chunk)
            self.digest.update(chunk)
            self.total.update(chunk)
            self.size += len(chunk)
            written += len(chunk)
        return written

    def _next(self):
        self._finish()
        path = self.directory / ('part-%03d' % len(self.parts))
        self.handle, self.size, self.digest = open(path, 'wb'), 0, hashlib.sha256()
        self.parts.append({'file': path.name})

    def _finish(self):
        if self.handle:
            self.handle.close()
            self.parts[-1].update(bytes=self.size, sha256=self.digest.hexdigest())
            self.handle = None

    def close(self):
        self._finish()
        super().close()


class PartReader(io.RawIOBase):
    def __init__(self, paths):
        self.paths, self.handle = list(paths), None

    def readable(self):
        return True

    def readinto(self, buffer):
        while True:
            if self.handle is None:
                if not self.paths:
                    return 0
                self.handle = open(self.paths.pop(0), 'rb')
            count = self.handle.readinto(buffer)
            if count:
                return count
            self.handle.close()
            self.handle = None


def safe_extract(archive, destination):
    if hasattr(tarfile, 'data_filter'):
        archive.extractall(destination, filter='data')
        return
    for member in archive:  # Python without extraction filters
        name = Path(member.name)
        if name.is_absolute() or '..' in name.parts or not (member.isfile() or member.isdir()):
            raise CacheError('unsafe archive member: ' + member.name)
        archive.extract(member, destination)


# ---------------------------------------------------------------- commands

def cmd_status(config, _args):
    status = {'target': config['name'], 'remote': REMOTE, 'toolchain': toolchain_present()}
    manifest = read_manifest(config)
    status['local_project'] = config['gpr'].is_file()
    if manifest:
        status['local'] = {k: manifest.get(k) for k in ('source', 'branch', 'compat_key', 'restored_at',
                                                         'created_at', 'check')}
        status['local']['recipe_stale'] = manifest.get('recipe_sha256') != recipe_fingerprint(config)
        status['local']['annotations_stale'] = manifest.get('annotations_sha256') != journal_sha(config)
    if status['toolchain']:
        status['compat_key'] = compat_key(compat_fields(config, toolchain_info()))
    try:
        status['snapshots'] = [{'branch': s['branch'], 'compatible': s['compat_key'] == status.get('compat_key')}
                               for s in remote_snapshots(config)]
    except CacheError as exc:
        status['snapshots_error'] = str(exc)
    print(json.dumps(status, indent=2))
    return 0


def restore(config):
    """Restore the newest compatible snapshot. Returns 0, or NO_SNAPSHOT."""
    manifest = read_manifest(config)
    if config['gpr'].is_file():
        if manifest is None:
            log('a local project exists without cache-manifest.json (made outside cache.py); using it as is')
            return 0
        ensure_toolchain()
        if manifest.get('compat') != compat_fields(config, toolchain_info()):
            raise CacheError('the local project was made with a different toolchain or stock; '
                             'move %s aside and restore again' % config['out_dir'])
        apply_annotations(config, manifest)
        log('local project present (%s)' % (manifest.get('branch') or manifest.get('source')))
        return 0
    ensure_toolchain()
    fields = compat_fields(config, toolchain_info())
    key = compat_key(fields)
    candidates = [s for s in remote_snapshots(config) if s['compat_key'] == key]
    if not candidates:
        log('no compatible snapshot for %s (compat key %s)' % (config['name'], key))
        return NO_SNAPSHOT
    work = ROOT / 'generated/ghidra-cache-download'
    for snapshot in candidates:
        started = time.time()
        log('fetching ' + snapshot['branch'])
        fetch_branch(snapshot['ref'], work)
        if not (work / 'manifest.json').is_file():
            log('skipping incomplete snapshot ' + snapshot['branch'])
            continue
        remote = json.loads((work / 'manifest.json').read_text(encoding='utf-8'))
        if remote.get('schema') != SCHEMA or remote.get('compat') != fields:
            log('skipping snapshot with mismatched manifest: ' + snapshot['branch'])
            continue
        total = hashlib.sha256()
        for part in remote['parts']:
            data_path = work / part['file']
            actual = sha256_file(data_path)
            if actual != part['sha256'] or data_path.stat().st_size != part['bytes']:
                raise CacheError('part %s of %s is corrupt' % (part['file'], snapshot['branch']))
            with open(data_path, 'rb') as handle:
                for block in iter(lambda: handle.read(1 << 20), b''):
                    total.update(block)
        if total.hexdigest() != remote['archive_sha256']:
            raise CacheError('archive checksum mismatch in ' + snapshot['branch'])
        staging = config['out_dir'].with_name(config['out_dir'].name + '.restoring')
        if staging.exists():
            shutil.rmtree(staging)
        staging.mkdir(parents=True)
        reader = io.BufferedReader(PartReader(work / p['file'] for p in remote['parts']), 1 << 20)
        with tarfile.open(fileobj=reader, mode='r|gz') as archive:
            safe_extract(archive, staging)
        shutil.rmtree(work)
        config['out_dir'].mkdir(parents=True, exist_ok=True)
        for entry in staging.iterdir():
            target = config['out_dir'] / entry.name
            if target.exists():
                shutil.rmtree(target) if target.is_dir() else target.unlink()
            entry.rename(target)
        staging.rmdir()
        check = project_check(config)
        if check != remote['check']:
            rejected = config['out_dir'].with_name(config['out_dir'].name + '.rejected-' + str(int(time.time())))
            config['out_dir'].rename(rejected)
            raise CacheError('restored project does not match its manifest (%s vs %s); moved to %s'
                             % (check, remote['check'], rejected))
        local = dict(remote, source='snapshot', branch=snapshot['branch'],
                     restored_at=datetime.datetime.now(datetime.timezone.utc).isoformat(timespec='seconds'))
        write_manifest(config, local)
        log('restored %s in %.0f s: %d functions' % (snapshot['branch'], time.time() - started,
                                                       check['function_count']))
        if local.get('recipe_sha256') != recipe_fingerprint(config):
            log('NOTE: import/analysis scripts changed since this snapshot; results are still for the same '
                'stock, but rerun `cache.py analyse --force` if the change affects discovery')
        apply_annotations(config, local)
        return 0
    log('no complete compatible snapshot found')
    return NO_SNAPSHOT


def cmd_restore(config, args):
    if args.background:
        logfile = ROOT / 'generated/ghidra-cache-restore.log'
        logfile.parent.mkdir(parents=True, exist_ok=True)
        handle = open(logfile, 'a', encoding='utf-8')
        subprocess.Popen([sys.executable, __file__, '--target', config['name'], 'restore'], cwd=ROOT,
                         stdout=handle, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                         start_new_session=True)
        log('restoring in the background; log: ' + str(logfile))
        return 0
    with Lock():
        return restore(config)


def stock_path(config):
    configured = os.environ.get('OM5_STOCK') if config['name'] == 'E148-1100' else None
    if configured:
        return Path(configured)
    folder = ROOT / 'generated/stock'
    folder.mkdir(parents=True, exist_ok=True)
    path = folder / config['stock_file']
    if not path.is_file() or sha256_file(path) != config['stock_sha256']:
        run([sys.executable, ROOT / 'tools/fetch_stock.py', config['model_code']], cwd=folder)
    return path


def analyse(config, force=False):
    if config['name'] != 'E148-1100':
        raise CacheError('no import recipe for %s yet: add one (headless.py is E148-specific)' % config['name'])
    if config['gpr'].is_file():
        if not force:
            raise CacheError('a project already exists; use --force to move it aside and analyse afresh')
        aside = config['out_dir'].with_name(config['out_dir'].name + '.old-' + str(int(time.time())))
        config['out_dir'].rename(aside)
        log('moved the existing project to ' + str(aside))
    ensure_toolchain()
    atlas = ensure_atlas()
    stock = stock_path(config)
    started = time.time()
    log('full analysis: about 11 minutes')
    with open(ROOT / 'generated/ghidra-full-analysis.log', 'w', encoding='utf-8') as handle:
        result = run([sys.executable, HERE / 'headless.py', '--stock', stock, '--atlas', atlas,
                      '--ghidra', ghidra_home(), '--out', config['out_dir'], '--analyze'],
                     env=dict(os.environ, JAVA_HOME=str(java_home())), stdout=handle,
                     stderr=subprocess.STDOUT, check=False)
    if result.returncode or not config['gpr'].is_file():
        raise CacheError('analysis failed; see generated/ghidra-full-analysis.log')
    fields = compat_fields(config, toolchain_info())
    manifest = {'schema': SCHEMA, 'compat': fields, 'compat_key': compat_key(fields), 'source': 'fresh-analysis',
                'recipe_sha256': recipe_fingerprint(config), 'toolchain': toolchain_info(),
                'analysis_seconds': round(time.time() - started),
                'created_at': datetime.datetime.now(datetime.timezone.utc).isoformat(timespec='seconds')}
    write_manifest(config, manifest)
    manifest = apply_annotations(config, manifest)
    manifest['check'] = project_check(config)
    write_manifest(config, manifest)
    log('analysis finished in %d s; run `cache.py save` to share it' % manifest['analysis_seconds'])
    return 0


def cmd_adopt(config, _args):
    """Write a manifest for a complete project made directly with headless.py --analyze."""
    with Lock():
        if not config['gpr'].is_file():
            raise CacheError('no project at ' + str(config['gpr']))
        if read_manifest(config):
            raise CacheError('project is already managed')
        if not (config['out_dir'] / 'analysis-report.json').is_file():
            raise CacheError('analysis-report.json missing: adopt only fully analysed projects')
        fields = compat_fields(config, toolchain_info())
        manifest = {'schema': SCHEMA, 'compat': fields, 'compat_key': compat_key(fields), 'source': 'adopted',
                    'recipe_sha256': recipe_fingerprint(config), 'toolchain': toolchain_info(),
                    'created_at': datetime.datetime.now(datetime.timezone.utc).isoformat(timespec='seconds')}
        manifest = apply_annotations(config, manifest)
        manifest['check'] = project_check(config)
        write_manifest(config, manifest)
        log('adopted: %d functions' % manifest['check']['function_count'])
        return 0


def cmd_analyse(config, args):
    with Lock():
        return analyse(config, args.force)


def cmd_ensure(config, _args):
    with Lock():
        result = restore(config)
        if result != NO_SNAPSHOT:
            return result
        analyse(config)
        log('fresh analysis complete; saving it as the first snapshot')
        return save(config, keep=2)


def save(config, keep):
    manifest = read_manifest(config)
    if not config['gpr'].is_file() or manifest is None:
        raise CacheError('no managed local project to save (run ensure or analyse first)')
    if project_open(config):
        raise CacheError('project is open in another Ghidra process; close it first')
    manifest = apply_annotations(config, manifest)
    check = project_check(config)
    fields = compat_fields(config, toolchain_info())
    key = compat_key(fields)
    existing = remote_snapshots(config)
    generation = 1 + max([s['generation'] for s in existing if s['compat_key'] == key] or [0])
    branch = 'snapshots/%s/%s/g%04d' % (config['name'], key, generation)
    work = ROOT / 'generated/ghidra-cache-upload'
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    started = time.time()
    writer = PartWriter(work)
    with tarfile.open(fileobj=writer, mode='w|gz', compresslevel=6) as archive:
        for name in SNAPSHOT_ENTRIES:
            path = config['out_dir'] / name
            if path.exists():
                archive.add(path, arcname=name,
                            filter=lambda info: None if '.lock' in Path(info.name).name else info)
    writer.close()
    remote = {'schema': SCHEMA, 'compat': fields, 'compat_key': key, 'generation': generation,
              'recipe_sha256': recipe_fingerprint(config), 'toolchain': toolchain_info(),
              'annotations_sha256': journal_sha(config), 'check': check, 'parts': writer.parts,
              'archive_sha256': writer.total.hexdigest(),
              'archive_bytes': sum(p['bytes'] for p in writer.parts),
              'created_at': datetime.datetime.now(datetime.timezone.utc).isoformat(timespec='seconds'),
              'parent': manifest.get('branch'), 'source_commit': git(
                  '-C', ROOT, 'rev-parse', 'HEAD', capture_output=True, text=True).stdout.strip()}
    log('packed %d parts, %.1f MB, in %.0f s' % (len(writer.parts), remote['archive_bytes'] / 1e6,
                                                   time.time() - started))
    git('init', '-q', work)
    git('-C', work, 'checkout', '-q', '--orphan', 'snapshot')
    identity = ['-c', 'user.name=caduceus cache', '-c', 'user.email=cache@invalid']
    # One part per commit and push keeps each HTTP request under the proxy's size limits. The manifest is
    # pushed last: restore ignores a branch without one, so a half-uploaded snapshot is never used. A
    # concurrent save of the same generation is refused as a non-fast-forward push.
    for part in writer.parts:
        git('-C', work, 'add', part['file'])
        git('-C', work, *identity, 'commit', '-q', '-m', '%s %s' % (branch, part['file']))
        git('-C', work, 'push', '-q', REMOTE, 'HEAD:refs/heads/' + branch)
    (work / 'manifest.json').write_text(json.dumps(remote, indent=2, sort_keys=True) + '\n', encoding='utf-8')
    git('-C', work, 'add', 'manifest.json')
    git('-C', work, *identity, 'commit', '-q', '-m', 'Complete ' + branch)
    git('-C', work, 'push', '-q', REMOTE, 'HEAD:refs/heads/' + branch)
    shutil.rmtree(work)
    # Claude Code cloud sessions may not delete branches (the git proxy refuses it): pruning is best effort.
    for old in [s for s in existing if s['compat_key'] == key][max(keep - 1, 0):]:
        result = git('push', '-q', REMOTE, '--delete', old['branch'], check=False, capture_output=True)
        log(('pruned ' if result.returncode == 0 else 'could not delete (delete it from a local clone): ')
            + old['branch'])
    write_manifest(config, dict(remote, source='snapshot', branch=branch))
    log('saved %s in %.0f s' % (branch, time.time() - started))
    return 0


def cmd_save(config, args):
    with Lock():
        return save(config, args.keep)


def cmd_annotate(config, args):
    address = '0x%08x' % int(args.address, 0)
    if args.function or args.label:
        kind, field, value = ('function' if args.function else 'label'), 'name', args.function or args.label
        if not NAME.match(value):
            raise CacheError('names must match ' + NAME.pattern)
    else:
        kind, field, value = args.type, 'text', args.comment
    journal = load_journal(config)
    entries = [e for e in journal['entries'] if (e['address'], e['kind']) != (address, kind)]
    entry = {'address': address, 'kind': kind, field: value,
             'added': datetime.date.today().isoformat()}
    if args.note:
        entry['note'] = args.note
    entries.append(entry)
    journal['entries'] = sorted(entries, key=lambda e: (e['address'], e['kind']))
    config['journal_path'].parent.mkdir(parents=True, exist_ok=True)
    config['journal_path'].write_text(json.dumps(journal, indent=1) + '\n', encoding='utf-8')
    log('recorded %s %s at %s in %s' % (kind, value, address, config['annotations']))
    if config['gpr'].is_file() and not args.no_apply:
        with Lock():
            apply_annotations(config)
    return 0


def cmd_toolchain(_config, _args):
    with Lock():
        ensure_toolchain()
    print(json.dumps(dict(toolchain_info(), ghidra_home=str(ghidra_home()), java_home=str(java_home()))))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--target', default=os.environ.get('OM5_GHIDRA_TARGET', 'E148-1100'))
    sub = parser.add_subparsers(dest='command', required=True)
    sub.add_parser('status').set_defaults(func=cmd_status)
    sub.add_parser('ensure').set_defaults(func=cmd_ensure)
    p = sub.add_parser('restore')
    p.add_argument('--background', action='store_true')
    p.set_defaults(func=cmd_restore)
    p = sub.add_parser('analyse')
    p.add_argument('--force', action='store_true')
    p.set_defaults(func=cmd_analyse)
    p = sub.add_parser('save')
    p.add_argument('--keep', type=int, default=2, help='generations to keep per compat key (default 2)')
    p.set_defaults(func=cmd_save)
    p = sub.add_parser('annotate')
    p.add_argument('address')
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument('--function')
    group.add_argument('--label')
    group.add_argument('--comment')
    p.add_argument('--type', choices=COMMENT_TYPES, default='plate', help='comment type (default plate)')
    p.add_argument('--note', help='evidence, e.g. research note path')
    p.add_argument('--no-apply', action='store_true')
    p.set_defaults(func=cmd_annotate)
    sub.add_parser('toolchain').set_defaults(func=cmd_toolchain)
    sub.add_parser('adopt').set_defaults(func=cmd_adopt)
    args = parser.parse_args(argv)
    try:
        return args.func(target_config(args.target), args)
    except (CacheError, OSError, subprocess.CalledProcessError) as exc:
        log('ERROR: ' + str(exc))
        return 1


if __name__ == '__main__':
    sys.exit(main())

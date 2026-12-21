#!/usr/bin/env python3
"""The MN10300 cross compiler (binutils 2.45, GCC 13.3.0) at ~/opt/mn10300.

  ensure   use the installed one; else restore the prebuilt copy from the private cache repository; else build it
  save     pack the installed one and push it to the cache repository (a new branch; prints the SHA-256 to pin)

The prebuilt copy is for Linux x86-64. It is checked against BUNDLE_SHA256 before it is unpacked.
"""
import argparse
import hashlib
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tarfile
import tempfile

CACHE = os.environ.get('OM5_TOOLCHAIN_REMOTE', 'https://github.com/xulfr/caduceus-ghidra-cache')
BRANCH = 'toolchains/mn10300-binutils2.45-gcc13.3.0/g0001'
BUNDLE = 'mn10300.tar.xz'
BUNDLE_SHA256 = 'f0ef189fb9615adc69e7d09798e90678923cd243ed8cd3416b195e47f3f96a13'
OMKIT = 'https://github.com/necrostaz/omkit'
PREFIX = Path.home() / 'opt/mn10300'
LOG = Path(tempfile.gettempdir()) / 'mn10300-build.log'


def run(*command, **kwargs):
    return subprocess.run([str(c) for c in command], check=True, **kwargs)


def works(prefix):
    """The compiler reports the pinned version and compiles a function."""
    gcc = prefix / 'bin/mn10300-elf-gcc'
    if not gcc.is_file():
        return False
    try:
        version = run(gcc, '-dumpversion', capture_output=True, text=True).stdout.strip()
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / 'f.c'
            source.write_text('int f(int a) { return a * 3; }\n')
            run(gcc, '-Os', '-ffreestanding', '-c', source, '-o', Path(tmp) / 'f.o', capture_output=True)
    except (OSError, subprocess.CalledProcessError):
        return False
    return version == '13.3.0'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def unpack(bundle, expected, prefix):
    actual = sha256(bundle)
    if actual != expected:
        raise ValueError(f'{bundle.name}: SHA-256 {actual}, expected {expected}')
    prefix.parent.mkdir(parents=True, exist_ok=True)
    with tarfile.open(bundle) as archive:
        archive.extractall(prefix.parent, filter='data')


def restore(prefix):
    if (platform.system(), platform.machine()) != ('Linux', 'x86_64'):
        raise ValueError('the prebuilt copy is for Linux x86-64')
    with tempfile.TemporaryDirectory() as tmp:
        run('git', 'clone', '-q', '--depth', '1', '--branch', BRANCH, CACHE, Path(tmp) / 'c', capture_output=True,
            env={**os.environ, 'GIT_TERMINAL_PROMPT': '0'})
        unpack(Path(tmp) / 'c' / BUNDLE, BUNDLE_SHA256, prefix)


def build(prefix):
    print(f'building the compiler, 7 minutes or more; log: {LOG}', flush=True)
    with tempfile.TemporaryDirectory() as tmp, LOG.open('w') as log:
        run('git', 'clone', '-q', '--depth', '1', OMKIT, Path(tmp) / 'omkit', stdout=log, stderr=log)
        run('bash', Path(tmp) / 'omkit/toolchain/build-toolchain.sh', stdout=log, stderr=log,
            env={**os.environ, 'PREFIX': str(prefix)})


def ensure(prefix):
    if works(prefix):
        print(f'ready: {prefix}')
        return 0
    if prefix.exists():
        print(f'{prefix} is there but does not work; move it away and run this again')
        return 1
    try:
        restore(prefix)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f'no prebuilt copy ({exc}); is xulfr/caduceus-ghidra-cache attached?')
        try:
            build(prefix)
        except subprocess.CalledProcessError:
            print(f'the build failed; see {LOG}, then run this again (finished steps are kept)')
            return 1
    if not works(prefix):
        print(f'{prefix}: the compiler does not work')
        return 1
    print(f'ready: {prefix}')
    return 0


def save(prefix):
    if not works(prefix):
        print(f'no working compiler in {prefix}')
        return 1
    with tempfile.TemporaryDirectory() as tmp:
        repo, stage = Path(tmp) / 'c', Path(tmp) / 'mn10300'
        shutil.copytree(prefix, stage, symlinks=True)
        shutil.rmtree(stage / 'share', ignore_errors=True)  # manuals
        for path in stage.rglob('*'):  # debug information of the host programs only
            if path.is_file() and not path.is_symlink() and os.access(path, os.X_OK):
                subprocess.run(['strip', '--strip-unneeded', str(path)], capture_output=True, check=False)
        if not works(stage):
            print('the packed copy does not work; nothing pushed')
            return 1
        run('git', 'init', '-q', '-b', BRANCH, repo)
        run('tar', '-C', tmp, '-cJf', repo / BUNDLE, 'mn10300', env={**os.environ, 'XZ_OPT': '-6 -T0'})
        print(f'{BUNDLE}: {(repo / BUNDLE).stat().st_size} bytes, SHA-256 {sha256(repo / BUNDLE)}')
        run('git', '-C', repo, 'add', BUNDLE)
        run('git', '-C', repo, 'commit', '-q', '-m', 'mn10300-elf binutils 2.45, GCC 13.3.0 (Linux x86-64)')
        run('git', '-C', repo, 'push', '-q', CACHE, 'HEAD:refs/heads/' + BRANCH)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('action', choices=['ensure', 'save'])
    parser.add_argument('--prefix', type=Path, default=PREFIX)
    args = parser.parse_args()
    return (ensure if args.action == 'ensure' else save)(args.prefix)


if __name__ == '__main__':
    sys.exit(main())

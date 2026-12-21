"""Package verified existing game inputs and the Linux/macOS source-build packages;
publish from a manual (workflow_dispatch) run with publish ticked."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import time
import zipfile


ELFS = {'file1': '06bd5fd7243144cd30cdd0c0023763a369738cb91b177b35e85f6a4782b4ca46',
        'file2': '5c0411a26247ef9974cd94b844ac5aecbcbf4705db543f51814aeed89da0fd8d'}
GAME_INPUTS = ('game/', 'media/', 'network/', 'runtime/', 'recomp/', 'src/',
               'cmake/', 'deps/', 'third_party/', 'tools/local_build/', 'tools/parallel_gs_backend/',
               'tools/vu_whole_aot/', 'tools/elf_analyze/')
REPOSITORY = r'[A-Za-z0-9](?:[A-Za-z0-9-]{0,38})/[A-Za-z0-9._-]{1,100}'
TAG = r'v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-([0-9A-Za-z]+(?:[.-][0-9A-Za-z]+)*))?'
PRIVATE_SUFFIXES = ('.iso', '.elf', '.obj', '.db', '.ps2')
PRIVATE_NAMES = ('reo_recomp', 'reo_recomp.exe', 'reo_recomp_file2', 'reo_recomp_file2.exe',
                 'reo_launcher_game.exe')
# Linux and macOS players compile the game from their own disc with tools/<os>/build.py, so
# their packages hold the published launcher (in a <platform>/ folder, linked as
# Outbreak.Launcher) and this commit's game source as game-source.zip. They carry no sealed
# kit and no distribution.json, which would switch the launcher to the Windows kit layout.
PLATFORMS = {
    'linux-x64': {'label': 'Linux-x64', 'bridge': 'libReo.Platform.so', 'start': 'StartLauncher.sh',
                  'build': 'tools/linux/build.py', 'name': 'Linux x64'},
    'osx-arm64': {'label': 'macOS-arm64', 'bridge': 'libReo.Platform.dylib',
                  'start': 'StartOutbreakMac.command', 'build': 'tools/macos/build.py',
                  'name': 'macOS (Apple Silicon)'},
}


def run(*args, cwd=None, input=None):
    result = subprocess.run(args, cwd=cwd, input=input, text=True, capture_output=True)
    if result.returncode:
        detail = result.stderr.strip()
        for key in ('GH_TOKEN', 'GITHUB_TOKEN', 'RELEASE_TOKEN'):
            if os.environ.get(key):
                detail = detail.replace(os.environ[key], '[redacted]')
        raise RuntimeError(f'{args[0]} failed ({result.returncode}): {detail}')
    return result.stdout.strip()


def api(path, method='GET', data=None):
    command = ['gh', 'api', '--method', method, path]
    if data is not None:
        command += ['--input', '-']
    result = run(*command, input=None if data is None else json.dumps(data))
    return json.loads(result) if result else None


def options(tag, prerelease, publication):
    match = re.fullmatch(TAG, tag)
    if not match or bool(match[4]) != prerelease:
        raise ValueError('Use vMAJOR.MINOR.PATCH for stable, or add a suffix for a prerelease.')
    if publication not in ('validate-only', 'publish'):
        raise ValueError('Unknown publication mode.')
    return {'tag': tag, 'version': '.'.join(match.groups()[:3]), 'prerelease': prerelease,
            'publication': publication}


def requested_options():
    """Releases are manual: a dispatched run validates, or publishes when asked.

    A run with PUBLISH=true creates its tag on the dispatched commit only after every
    package check passed (see create_tag). Without it the run is a dry run. Any other
    event, such as a pushed tag, is refused. The suffix decides the kind: v2.0.0-rc1 is
    a prerelease, v2.0.0 is stable.
    """
    event = os.environ.get('GITHUB_EVENT_NAME', 'workflow_dispatch')
    if event != 'workflow_dispatch':
        raise ValueError('Releases are manual: run Actions > Prepare release > Run workflow '
                         f'(this run was started by {event!r}).')
    publication = 'publish' if os.environ.get('PUBLISH') == 'true' else 'validate-only'
    return options(os.environ['RELEASE_TAG'], os.environ['PRERELEASE'] == 'true', publication)


def inputs_repository():
    """Repository whose release supplies the game kits: this one unless another is named."""
    repo = os.environ.get('INPUTS_REPOSITORY', '').strip() or os.environ['GITHUB_REPOSITORY']
    if not re.fullmatch(REPOSITORY, repo) or '..' in repo:
        raise ValueError('Name the input release repository as owner/name.')
    return repo


def sha(path):
    with Path(path).open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def write_json(path, value):
    Path(path).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def entries(archive):
    result = {}
    for item in archive.infolist():
        name = item.filename.rstrip('/')
        parts = name.split('/')
        if (not name or '\\' in name or ':' in name or name.startswith('/') or
                any(p in ('', '.', '..') or p.endswith((' ', '.')) for p in parts)):
            raise ValueError('Unsafe archive path: ' + item.filename)
        key = name.casefold()
        if key in result:
            raise ValueError('Duplicate archive path: ' + name)
        result[key] = item
    return {item.filename: item for item in result.values() if not item.is_dir()}


def verify_files(archive, inventory, manifest_name):
    members = entries(archive)
    expected = {manifest_name}
    if not inventory:
        raise ValueError('Empty archive inventory.')
    for item in inventory:
        name = item['path']
        if name in expected or name not in members:
            raise ValueError('Invalid inventory member: ' + name)
        expected.add(name)
        with archive.open(members[name]) as source:
            actual = hashlib.file_digest(source, 'sha256').hexdigest()
        if actual != item['sha256']:
            raise ValueError('Archive hash mismatch: ' + name)
        if 'bytes' in item and item['bytes'] != members[name].file_size:
            raise ValueError('Archive size mismatch: ' + name)
    if set(members) != expected:
        raise ValueError('Archive contains unlisted files.')


def verify_kit_patches(archive, members, game):
    for name in sorted(members):
        if not name.endswith('.patch') or not name.startswith(('source/third_party/patches/ps2recomp/',
                                                               'notices/source-updates/')):
            continue
        target = None
        added = {}
        for line in archive.read(name).decode('utf-8', errors='replace').splitlines():
            if line.startswith('+++ b/'):
                target = line[6:].strip()
                added.setdefault(target, [])
            elif target and line.startswith('+') and not line.startswith('+++'):
                text = line[1:].strip()
                if text:
                    added[target].append(text)
        for rel, lines in added.items():
            if not rel.startswith(('ps2xRuntime/', 'ps2xRecomp/include/')):
                continue
            kit_path = 'source/third_party/PS2Recomp/' + rel
            if kit_path not in members:
                raise ValueError(f'Missing SDK target in {game} kit for {name}: {kit_path}')
            body = archive.read(kit_path).decode('utf-8', errors='replace')
            if any(line not in body for line in lines):
                raise ValueError(f'Unapplied SDK patch in {game} kit: {name} -> {rel}')
    audio_override = 'source/recomp/overrides/reo_audio.h'
    if audio_override in members and b'pauseNow' in archive.read(audio_override):
        for suffix in ('CriAudio.h', 'CriAudio.cpp'):
            cri = 'source/third_party/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/' + suffix
            if cri not in members or b'pauseNow' not in archive.read(cri):
                raise ValueError(f'Audio override in {game} kit requires patched {suffix}.')


def verify_kit(path, manifest_path, game):
    with zipfile.ZipFile(path) as archive:
        manifest_bytes = archive.read('build-kit.json')
        manifest = json.loads(manifest_bytes)
        if (manifest.get('format') != 1 or manifest.get('architecture') != 'win-x64' or
                manifest.get('toolchain') != 'llvm-mingw' or manifest.get('elfSha256') != ELFS[game]):
            raise ValueError('Incompatible sealed ' + game + ' kit.')
        verify_files(archive, manifest['files'], 'build-kit.json')
        members = entries(archive)
        for name in members:
            if (PurePosixPath(name).suffix.lower() in ('.iso', '.elf', '.obj', '.bin', '.ps2', '.db') or
                    PurePosixPath(name).name.lower() in ('reo_recomp.exe', 'reo_recomp_file2.exe', 'reo_launcher_game.exe')):
                raise ValueError('Private/game-derived content in input kit: ' + name)
        verify_kit_patches(archive, members, game)
        if manifest_path is not None:
            Path(manifest_path).write_bytes(manifest_bytes)


def check_reuse(changed):
    # Server source is rebuilt separately; its edits do not change the game kits.
    affected = [p for p in changed if not p.startswith('network/server/') and
                (p.startswith(GAME_INPUTS) or p in ('CMakeLists.txt', '.gitmodules'))]
    if affected:
        raise ValueError('Refresh and validate the sealed game inputs before release; changed inputs: ' +
                         ', '.join(affected[:12]))


def verify_package(path, tag=None, prerelease=None, source=None):
    with zipfile.ZipFile(path) as archive:
        verify_files(archive, json.loads(archive.read('package-manifest.json').decode('utf-8-sig')),
                     'package-manifest.json')
        members = entries(archive)
        required = {'Outbreak.Launcher.exe', 'XINPUT1_4.dll', 'reo-movie-check.exe',
                    'build-inputs.zip', 'build-inputs-file2.zip', 'distribution.json',
                    'network-server/server-manifest.json', 'THIRD-PARTY-NOTICES.txt',
                    'recomplauncher.json'}
        if not required <= set(members):
            raise ValueError('Incomplete player package.')
        recomp_launcher = json.loads(archive.read('recomplauncher.json').decode('utf-8-sig'))
        if (recomp_launcher.get('format') != 1 or
                'Outbreak.Launcher.exe' not in recomp_launcher.get('start', {}).get('program', [])):
            raise ValueError('recomplauncher.json does not start the packaged launcher.')
        for name in members:
            if (PurePosixPath(name).suffix.lower() in ('.iso', '.elf', '.obj', '.db', '.ps2') or
                    PurePosixPath(name).name.lower() in ('reo_recomp.exe', 'reo_recomp_file2.exe', 'reo_launcher_game.exe')):
                raise ValueError('Private game content in player package.')
        for game, kit_name in (('file1', 'build-inputs.zip'), ('file2', 'build-inputs-file2.zip')):
            verify_kit(io.BytesIO(archive.read(kit_name)), None, game)
        distribution = json.loads(archive.read('distribution.json').decode('utf-8-sig'))
        if tag is not None and (distribution.get('releaseTag') != tag or
                               distribution.get('prerelease') is not prerelease or
                               distribution.get('revision') != source or
                               distribution.get('version') != options(tag, prerelease, 'validate-only')['version']):
            raise ValueError('Player package release identity mismatch.')
        return distribution


def release_source(root, opts):
    """The dispatched commit, refused unless it may carry this version (every platform job)."""
    source = run('git', 'rev-parse', 'HEAD', cwd=root)
    if source != os.environ['GITHUB_SHA']:
        raise ValueError('Checkout does not match the dispatched commit.')
    if not opts['prerelease']:
        if opts['publication'] == 'publish':
            try:
                run('git', 'merge-base', '--is-ancestor', source, 'refs/remotes/origin/main', cwd=root)
            except RuntimeError:
                raise ValueError('Stable release tags must point to a commit on main.') from None
        elif os.environ['GITHUB_REF'] != 'refs/heads/main':
            raise ValueError('Select main when preparing a stable release.')
    version_source = (root / 'launcher/Updates.cs').read_text(encoding='utf-8-sig')
    if not re.search(r'DefaultVersion\s*=\s*"' + re.escape(opts['version']) + '"', version_source):
        raise ValueError('Commit the matching launcher DefaultVersion before preparing this version.')
    return source


def private_member(name):
    path = PurePosixPath(name)
    return path.suffix.lower() in PRIVATE_SUFFIXES or path.name.lower() in PRIVATE_NAMES


def platform_package_name(tag, platform):
    return f'RE-Outbreak-{tag}-{PLATFORMS[platform]["label"]}.zip'


def zip_member(archive, name, data, executable, date_time):
    info = zipfile.ZipInfo(name, date_time)
    info.create_system = 3  # Unix, so unzip and Archive Utility restore the permissions.
    info.external_attr = (stat.S_IFREG | (0o755 if executable else 0o644)) << 16
    info.compress_type = zipfile.ZIP_DEFLATED
    archive.writestr(info, data, compresslevel=9)


# Linux/macOS packages hold only the built launcher and the game source it compiles from the
# player's disc. The source is one archive; the launcher unpacks it into its data folder.
GAME_SOURCE = 'game-source.zip'
GAME_SOURCE_EXCLUDE = ('docs', 'launcher', 'examples', '.github', 'tools/release', 'tools/ci',
                       'tools/launcher')
PACKAGE_NOTICES = ('LICENSE', 'NOTICE.md', 'PATCH_NOTES.md')


def verify_platform_package(path, tag, prerelease, source, platform):
    spec = PLATFORMS[platform]
    prefix = platform_package_name(tag, platform)[:-len('.zip')] + '/'
    launcher = platform + '/'
    with zipfile.ZipFile(path) as archive:
        members = entries(archive)
        if any(not name.startswith(prefix) for name in members):
            raise ValueError('Platform package files must sit in its top folder.')
        names = {name[len(prefix):] for name in members}
        required = {'release.json', GAME_SOURCE, 'Outbreak.Launcher', launcher + 'Outbreak.Launcher',
                    launcher + spec['bridge'], *PACKAGE_NOTICES}
        if not required <= names:
            raise ValueError('Incomplete platform package: ' + ', '.join(sorted(required - names)))
        allowed = ('LICENSES/',  launcher)
        extra = {n for n in names - required if not n.startswith(allowed)}
        if extra:
            raise ValueError('Platform package holds more than the launcher build: ' + ', '.join(sorted(extra)[:8]))
        for name in names:
            if private_member(name):
                raise ValueError('Private game content in platform package: ' + name)
            # The launcher finds its root by these files; release.json is this package's marker.
            if PurePosixPath(name).name in ('distribution.json', 'native-build.json', 'CMakeLists.txt'):
                raise ValueError('Platform package must not look like a Windows, prebuilt or source layout.')
        link = members[prefix + 'Outbreak.Launcher']
        if (link.external_attr >> 16) & 0o170000 != stat.S_IFLNK or \
                archive.read(link).decode() != launcher + 'Outbreak.Launcher':
            raise ValueError('Outbreak.Launcher must link to ' + launcher + 'Outbreak.Launcher')
        if not (members[prefix + launcher + 'Outbreak.Launcher'].external_attr >> 16) & 0o100:
            raise ValueError('Platform package launcher is not executable.')
        identity = json.loads(archive.read(prefix + 'release.json'))
        expected = {'format': 1, 'layout': 'launcher-and-game-source', 'platform': platform, 'releaseTag': tag,
                    'version': options(tag, prerelease, 'validate-only')['version'],
                    'prerelease': prerelease, 'revision': source,
                    'gameSourceSha256': hashlib.sha256(archive.read(prefix + GAME_SOURCE)).hexdigest()}
        if any(identity.get(key) != value for key, value in expected.items()):
            raise ValueError('Platform package release identity mismatch.')
        with zipfile.ZipFile(io.BytesIO(archive.read(prefix + GAME_SOURCE))) as game:
            inner = {n for n in game.namelist() if not n.endswith('/')}
            missing = {'CMakeLists.txt', spec['build']} - inner
            if missing:
                raise ValueError('game-source.zip is missing ' + ', '.join(sorted(missing)))
            if any(private_member(n) for n in inner):
                raise ValueError('Private game content in game-source.zip')
            if any(n.split('/')[0] in ('docs', 'launcher') for n in inner):
                raise ValueError('game-source.zip holds more than the game build needs.')


def package_platform(root, work, platform, launcher):
    """Linux/macOS package: the published launcher and the game source archive at this commit."""
    if platform not in PLATFORMS:
        raise ValueError('Unknown platform: ' + platform)
    opts = requested_options()
    source = release_source(root, opts)
    spec = PLATFORMS[platform]
    launcher = launcher.resolve()
    for name in ('Outbreak.Launcher', spec['bridge']):
        if not (launcher / name).is_file():
            raise ValueError('Published launcher is missing ' + name)
    work.mkdir(parents=True, exist_ok=False)
    name = platform_package_name(opts['tag'], platform)
    prefix = name[:-len('.zip')] + '/'
    game = work / GAME_SOURCE
    run('git', 'archive', '--format=zip', '-9', '-o', str(game), source, '--', '.',
        *(':!' + path for path in GAME_SOURCE_EXCLUDE), cwd=root)
    when = _zip_time(int(run('git', 'show', '-s', '--format=%ct', source, cwd=root)))
    package = work / name
    with zipfile.ZipFile(package, 'x') as archive:
        for path in sorted(launcher.rglob('*')):
            if path.is_symlink() or not (path.is_file() or path.is_dir()):
                raise ValueError('Published launcher may contain only regular files: ' + str(path))
            if path.is_file():
                relative = path.relative_to(launcher).as_posix()
                zip_member(archive, f'{prefix}{platform}/{relative}', path.read_bytes(),
                           path.stat().st_mode & 0o111, when)
        link = zipfile.ZipInfo(prefix + 'Outbreak.Launcher', when)
        link.create_system = 3
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        archive.writestr(link, f'{platform}/Outbreak.Launcher')
        zip_member(archive, prefix + GAME_SOURCE, game.read_bytes(), False, when)
        for notice in PACKAGE_NOTICES:
            zip_member(archive, prefix + notice, (root / notice).read_bytes(), False, when)
        for path in sorted((root / 'LICENSES').rglob('*')):
            if path.is_file():
                zip_member(archive, prefix + path.relative_to(root).as_posix(), path.read_bytes(), False, when)
        identity = {'format': 1, 'layout': 'launcher-and-game-source', 'platform': platform,
                    'releaseTag': opts['tag'], 'version': opts['version'],
                    'prerelease': opts['prerelease'], 'revision': source,
                    'repository': os.environ['GITHUB_REPOSITORY'],
                    'launcher': f'{platform}/Outbreak.Launcher', 'gameBuild': spec['build'],
                    'gameSource': GAME_SOURCE, 'gameSourceSha256': sha(game)}
        zip_member(archive, prefix + 'release.json', json.dumps(identity, indent=2) + '\n', False, when)
    game.unlink()
    verify_platform_package(package, opts['tag'], opts['prerelease'], source, platform)
    (work / (name + '.sha256')).write_text(sha(package) + '  ' + name + '\n', encoding='ascii')
    print(json.dumps({'package': name, 'sha256': sha(package), 'source': source}))


def _zip_time(seconds):
    return time.gmtime(max(seconds, 315532800))[:6]  # ZIP cannot store dates before 1980.


def attach(work, extra, platforms):
    """Add the Linux/macOS packages, re-verified, to the Windows release plan."""
    opts = verified_plan(work)
    assets = work / 'assets'
    expected = set()
    names = []
    for platform in platforms:
        if platform not in PLATFORMS:
            raise ValueError('Unknown platform: ' + platform)
        name = platform_package_name(opts['tag'], platform)
        package = extra / name
        checksum = extra / (name + '.sha256')
        if not package.is_file() or not checksum.is_file():
            raise ValueError('Missing platform package: ' + name)
        if checksum.read_text(encoding='ascii') != sha(package) + '  ' + name + '\n':
            raise ValueError('Platform package checksum mismatch: ' + name)
        verify_platform_package(package, opts['tag'], opts['prerelease'], opts['source'], platform)
        expected |= {name, name + '.sha256'}
        names.append(PLATFORMS[platform]['name'])
    found = {p.name for p in extra.iterdir()} if extra.is_dir() else set()
    if found != expected:
        raise ValueError('Unexpected platform release files: ' + ', '.join(sorted(found ^ expected)))
    for name in sorted(expected):
        if (assets / name).exists():
            raise ValueError('Release asset already exists: ' + name)
        shutil.copyfile(extra / name, assets / name)
    opts['assets'] = [{'name': p.name, 'sha256': sha(p)} for p in sorted(assets.iterdir())]
    opts['platforms'] = ['win-x64', *platforms]
    write_json(work / 'release-plan.json', opts)
    if names:
        with (work / 'release-notes.md').open('a', encoding='utf-8') as notes:
            notes.write(f'\n{" and ".join(names)} packages hold the launcher and the game source for this version. '
                        'Extract the zip and run Outbreak.Launcher; Import your disc and the launcher '
                        'compiles the game on your computer (see docs/LINUX.md). No game build is included.\n')
    print(json.dumps({'assets': [a['name'] for a in opts['assets']]}))


def prepare(root, work):
    opts = requested_options()
    repo, seed = os.environ['GITHUB_REPOSITORY'], os.environ['INPUTS_RELEASE']
    if not re.fullmatch(TAG, seed):
        raise ValueError('Select an existing versioned release for the game input kits.')
    inputs_repo = inputs_repository()
    source = release_source(root, opts)
    seed_ref = 'refs/tags/' + seed
    if inputs_repo != repo:
        # Another repository's tag is fetched into its own namespace so it can never
        # replace or shadow a tag of this repository.
        seed_ref = 'refs/release-inputs/' + seed
        try:
            run('git', 'fetch', '--no-tags', '--force', f'https://github.com/{inputs_repo}.git',
                f'refs/tags/{seed}:{seed_ref}', cwd=root)
        except RuntimeError:
            raise ValueError(f'{inputs_repo} has no tag {seed}. Set inputs_release and inputs_repository '
                             'to a published release that has the game kits.') from None
    try:
        seed_source = run('git', 'rev-parse', seed_ref + '^{commit}', cwd=root)
    except RuntimeError:
        raise ValueError(f'{inputs_repo} has no tag {seed}. Set inputs_release and inputs_repository '
                         'to a published release that has the game kits (they are published by '
                         'Ninjacornix/reo).') from None
    changed = run('git', 'diff', '--no-renames', '--name-only', seed_source, source, cwd=root).splitlines()
    check_reuse(changed)
    work.mkdir(parents=True, exist_ok=False)
    metadata = api(f'repos/{inputs_repo}/releases/tags/{seed}')
    if metadata.get('draft'):
        raise ValueError('Reuse kits from an existing published release.')
    names = [f'RE-Outbreak-{seed}-Windows-x64.zip', f'RE-Outbreak-{seed}-Dependency-Sources.zip']
    assets = {item['name']: item for item in metadata['assets']}
    for name in names:
        asset = assets[name]
        if not re.fullmatch(r'sha256:[0-9a-f]{64}', asset.get('digest') or ''):
            raise ValueError('Input release asset has no GitHub SHA-256 digest: ' + name)
        run('gh', 'release', 'download', seed, '--repo', inputs_repo, '--pattern', name, '--dir', str(work))
        if sha(work / name) != asset['digest'][7:]:
            raise ValueError('Downloaded release asset hash mismatch: ' + name)
    dist = verify_package(work / names[0], seed, bool(metadata['prerelease']), seed_source)
    with zipfile.ZipFile(work / names[0]) as archive:
        for game, name, kit_key, input_key in (
                ('file1', 'build-inputs.zip', 'kitSha256', 'inputsSha256'),
                ('file2', 'build-inputs-file2.zip', 'file2KitSha256', 'file2InputsSha256')):
            payload = work / name
            payload.write_bytes(archive.read(name))
            manifest = work / (game + '-build-kit.json')
            verify_kit(payload, manifest, game)
            if sha(payload) != dist[input_key] or sha(manifest) != dist[kit_key]:
                raise ValueError('Sealed kit does not match the input release identity.')
    with zipfile.ZipFile(work / names[1]) as archive:
        if archive.testzip() is not None:
            raise ValueError('Dependency source archive is corrupt.')
    opts.update(repository=repo, source=source, inputsRepository=inputs_repo, inputsRelease=seed,
                inputsSource=seed_source,
                dependencySources=names[1], dependencySourcesSha256=sha(work / names[1]),
                gameInputs={key: dist[key] for key in ('kitSha256', 'inputsSha256',
                                                      'file2KitSha256', 'file2InputsSha256')})
    write_json(work / 'options.json', opts)
    print(json.dumps({'tag': opts['tag'], 'source': source, 'publication': opts['publication'],
                      'inputsRepository': inputs_repo, 'inputsRelease': seed, 'gameInputsChanged': False}))


def patch_notes(root, tag):
    """The PATCH_NOTES.md section for this tag (its '## <tag>' heading to the next '## '), or None."""
    path = root / 'PATCH_NOTES.md'
    if not path.is_file():
        return None
    section = []
    for line in path.read_text(encoding='utf-8').splitlines():
        if line.startswith('## '):
            if section:
                break
            heading = line[3:].strip()
            if heading == tag or heading.startswith(tag + ' '):
                section.append(line)
        elif section:
            section.append(line)
    return '\n'.join(section).strip() or None


def finalize(work, root=None):
    opts = json.loads((work / 'options.json').read_text())
    assets = work / 'assets'
    assets.mkdir()
    package_name = f'RE-Outbreak-{opts["tag"]}-Windows-x64.zip'
    package = work / 'staged' / package_name
    dist = verify_package(package, opts['tag'], opts['prerelease'], opts['source'])
    if any(dist.get(key) != value for key, value in opts['gameInputs'].items()):
        raise ValueError('Player package changed the verified game input identity.')
    if sha(work / opts['dependencySources']) != opts['dependencySourcesSha256']:
        raise ValueError('Verified dependency source archive changed during packaging.')
    shutil.copyfile(package, assets / package_name)
    sources_name = f'RE-Outbreak-{opts["tag"]}-Dependency-Sources.zip'
    shutil.copyfile(work / opts['dependencySources'], assets / sources_name)
    for name in (package_name, sources_name):
        (assets / (name + '.sha256')).write_text(sha(assets / name) + '  ' + name + '\n', encoding='ascii')
    opts['assets'] = [{'name': p.name, 'sha256': sha(p)} for p in sorted(assets.iterdir())]
    write_json(work / 'release-plan.json', opts)
    notes = (os.environ.get('RELEASE_NOTES', '').strip() or patch_notes(root or Path.cwd(), opts['tag']) or
             '# RE: Outbreak ' + opts['tag'])
    notes += (f'\n\nBuilt from `{opts["source"]}`. Reuses unchanged, hash-verified File #1 and File #2 '
              f'game input kits and dependency sources from `{inputs_label(opts)}`. '
              'The launcher and package are rebuilt and checked in CI. Game compilation and gameplay '
              'are not rerun by this workflow.\n')
    (work / 'release-notes.md').write_text(notes, encoding='utf-8')


def inputs_label(opts):
    repo = opts.get('inputsRepository', opts['repository'])
    return opts['inputsRelease'] if repo == opts['repository'] else f'{repo}@{opts["inputsRelease"]}'


def verified_plan(work):
    """The release plan, refused unless it belongs to this commit and its assets are intact."""
    opts = json.loads((work / 'release-plan.json').read_text())
    options(opts['tag'], opts['prerelease'], opts['publication'])
    if opts['publication'] == 'validate-only':
        return opts
    if (opts['source'] != os.environ['GITHUB_SHA'] or
            opts['repository'] != os.environ['GITHUB_REPOSITORY']):
        raise ValueError('Release artifact belongs to another commit or repository.')
    for asset in opts['assets']:
        name = asset['name']
        if name != PurePosixPath(name).name or '\\' in name or ':' in name:
            raise ValueError('Invalid release asset name.')
        if sha(work / 'assets' / name) != asset['sha256']:
            raise ValueError('Release artifact hash mismatch: ' + name)
    return opts


def create_tag(work):
    """Manual publish runs: tag the validated commit, after packaging and checks passed.

    An existing tag is never moved; it must already name the validated commit.
    """
    opts = verified_plan(work)
    if opts['publication'] != 'publish':
        print('Validate-only: no GitHub tag created.')
        return
    repo, tag = opts['repository'], opts['tag']
    try:
        api(f'repos/{repo}/git/ref/tags/{tag}')
    except RuntimeError as error:
        if '404' not in str(error) and 'Not Found' not in str(error):
            raise
        api(f'repos/{repo}/git/refs', 'POST', {'ref': f'refs/tags/{tag}', 'sha': opts['source']})
        print(f'Created tag {tag} at {opts["source"]}.')
        return
    print(f'Tag {tag} already exists; publication checks that it names the validated commit.')


def publish(work):
    opts = verified_plan(work)
    if opts['publication'] == 'validate-only':
        print('Validate-only: no GitHub tag or release created.')
        return
    repo, tag = opts['repository'], opts['tag']
    # The tag (created by create_tag for this run, or one a maintainer pushed earlier
    # run) must still name the validated commit; CI never moves tags.
    ref = api(f'repos/{repo}/git/ref/tags/{tag}')['object']
    for _ in range(8):
        if ref['type'] != 'tag':
            break
        ref = api(f'repos/{repo}/git/tags/{ref["sha"]}')['object']
    if ref['type'] != 'commit' or ref['sha'] != opts['source']:
        raise ValueError('Existing tag does not point to the validated commit.')
    files = [str(work / 'assets' / item['name']) for item in opts['assets']]
    run('gh', 'release', 'create', tag, '--repo', repo, '--verify-tag', '--target', opts['source'],
        '--title', 'RE: Outbreak ' + tag, '--draft', '--notes-file', str(work / 'release-notes.md'), *files)
    release = api(f'repos/{repo}/releases/tags/{tag}')
    remote = {a['name']: a for a in release['assets']}
    for asset in opts['assets']:
        if remote.get(asset['name'], {}).get('digest') != 'sha256:' + asset['sha256']:
            raise ValueError('Uploaded asset verification failed; release remains a draft.')
    # Configure draft prereleases too; stable releases become Latest only when published.
    api(f'repos/{repo}/releases/{release["id"]}', 'PATCH',
        {'prerelease': opts['prerelease'], 'draft': opts['publication'] != 'publish',
         'make_latest': 'false' if opts['prerelease'] or opts['publication'] != 'publish' else 'true'})
    print(release['html_url'])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', choices=('prepare', 'package', 'finalize', 'attach', 'tag', 'publish'))
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--root', type=Path, default=Path.cwd())
    parser.add_argument('--platform', action='append', default=[],
                        help='package: the platform to package; attach: a platform package to require')
    parser.add_argument('--launcher', type=Path, help='package: the published launcher folder')
    parser.add_argument('--from', dest='extra', type=Path, help='attach: folder of platform packages')
    args = parser.parse_args()
    if args.command == 'prepare':
        prepare(args.root.resolve(), args.work.resolve())
    elif args.command == 'package':
        if len(args.platform) != 1 or args.launcher is None:
            parser.error('package needs one --platform and --launcher')
        package_platform(args.root.resolve(), args.work.resolve(), args.platform[0], args.launcher)
    elif args.command == 'attach':
        if args.extra is None:
            parser.error('attach needs --from')
        attach(args.work.resolve(), args.extra.resolve(), args.platform)
    elif args.command == 'finalize':
        finalize(args.work.resolve(), args.root.resolve())
    elif args.command == 'tag':
        create_tag(args.work.resolve())
    else:
        publish(args.work.resolve())

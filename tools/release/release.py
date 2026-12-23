"""Package the Windows, Linux and macOS source-build releases; publish from a manual
(workflow_dispatch) run with publish ticked.

Every package holds the single-file launcher and this commit's game source as one archive.
The launcher compiles the game from the player's own disc (tools/<os>/build.py); no package
carries a game build."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import struct
import subprocess
import tempfile
import time
import zipfile


TAG = r'v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-([0-9A-Za-z]+(?:[.-][0-9A-Za-z]+)*))?'
PRIVATE_SUFFIXES = ('.iso', '.elf', '.obj', '.db', '.ps2')
PRIVATE_NAMES = ('reo_recomp', 'reo_recomp.exe', 'reo_recomp_file2', 'reo_recomp_file2.exe',
                 'reo_launcher_game.exe')
# Players compile the game from their own disc with tools/<os>/build.py, so each package
# holds the single-file launcher with its native helpers and this commit's game source as one
# archive. Linux/macOS packages are marked by release.json. Windows packages are marked by
# distribution.json and keep the v1.x updater's contract (launcher/Updates.Package.cs): install
# mode "local-build", a package-manifest.json, and the game's build input as build-inputs.zip,
# which here is the game source (gameSource in distribution.json).
PLATFORMS = {
    'win-x64': {'label': 'Windows-x64', 'launcher': 'Outbreak.Launcher.exe', 'bridge': 'XINPUT1_4.dll',
                'helpers': ('reo-movie-check.exe',), 'build': 'tools/windows/build.py',
                'source': 'build-inputs.zip', 'identity': 'distribution.json', 'name': 'Windows x64'},
    'linux-x64': {'label': 'Linux-x64', 'launcher': 'Outbreak.Launcher', 'bridge': 'libReo.Platform.so',
                  'helpers': (), 'build': 'tools/linux/build.py', 'source': 'game-source.zip',
                  'identity': 'release.json', 'name': 'Linux x64'},
    'osx-arm64': {'label': 'macOS-arm64', 'launcher': 'Outbreak.Launcher', 'bridge': 'libReo.Platform.dylib',
                  'helpers': (), 'build': 'tools/macos/build.py', 'source': 'game-source.zip',
                  'identity': 'release.json', 'name': 'macOS (Apple Silicon)'},
}
# The updater accepts only packages naming this repository as their source (Updates.Repository).
# Packages name the repository their launcher updates from (launcher/Updates.cs Repository).
UPDATE_SOURCE = 'https://github.com/slurrps-mcgee/reo'
# Packages the launcher can update in place: each carries package-manifest.json.
UPDATABLE = ('win-x64', 'linux-x64')
# Windows packages also carry the player documents and the source-only network server.
WINDOWS_DOCUMENTS = ('README.md', 'REQUIREMENTS.md', 'recomplauncher.json')
# RecompLauncher installs these packages from the release (docs/RECOMPLAUNCHER.md): each carries
# recomplauncher.json at its top, naming its launcher in start.program.
RECOMPLAUNCHER_MANIFEST = 'recomplauncher.json'
RECOMPLAUNCHER_PLATFORMS = ('win-x64', 'linux-x64')
# On Linux, RecompLauncher installs an AppImage: the Linux package's files in usr/bin and
# recomplauncher.json at its root, on AppImage's type-2 runtime pinned here. RecompLauncher
# unpacks it and starts AppRun from that folder (it never mounts it).
APPIMAGE_PLATFORM = 'linux-x64'
APPIMAGE_RUNTIME = {
    'url': 'https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64',
    'sha256': '2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d',
}
APPIMAGE_ROOT_FILES = ('AppRun', RECOMPLAUNCHER_MANIFEST, 're-outbreak-enhanced.desktop',
                       're-outbreak-enhanced.png', '.DirIcon')
APPIMAGE_ICON = 'launcher/Assets/app-icon.png'
APPRUN = """#!/bin/sh
# RE: Outbreak Enhanced: the launcher and the game source are in usr/bin. RecompLauncher sets
# APPDIR to the folder it unpacked this AppImage into; run directly, the AppImage runtime does.
HERE=$(dirname "$(readlink -f "$0")")
APPDIR=${APPDIR:-$HERE}
export APPDIR
exec "$APPDIR/usr/bin/Outbreak.Launcher" "$@"
"""
DESKTOP_ENTRY = """[Desktop Entry]
Type=Application
Name=RE: Outbreak Enhanced
Comment=Builds Resident Evil Outbreak from your own disc and plays it
Exec=Outbreak.Launcher
Icon=re-outbreak-enhanced
Categories=Game;
Terminal=false
"""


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
    """RE-Outbreak-Enhanced-<OS>-<version>.zip, e.g. RE-Outbreak-Enhanced-Windows-x64-v2.0.0-rc1.zip.

    v1.x launchers still find the Windows zip: with no RE-Outbreak-<tag>-Windows-x64.zip they
    take a release's only .zip named RE-Outbreak-...Windows-x64... (Updates.ParseRelease)."""
    return f'RE-Outbreak-Enhanced-{PLATFORMS[platform]["label"]}-{tag}.zip'


def appimage_name(tag):
    """RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage: RecompLauncher picks a release's build by
    the system and processor words in its name. Our own updater takes only the .zip."""
    return f'RE-Outbreak-Enhanced-Linux-x64-{tag}.AppImage'


def zip_member(archive, name, data, executable, date_time):
    info = zipfile.ZipInfo(name, date_time)
    info.create_system = 3  # Unix, so unzip and Archive Utility restore the permissions.
    info.external_attr = (stat.S_IFREG | (0o755 if executable else 0o644)) << 16
    info.compress_type = zipfile.ZIP_DEFLATED
    archive.writestr(info, data, compresslevel=9)


# The game source is one archive; the launcher unpacks it into its data folder.
GAME_SOURCE_EXCLUDE = ('docs', 'launcher', 'examples', '.github', 'tools/release', 'tools/ci',
                       'tools/launcher')
# The Windows game embeds the launcher icon and its UTF-8 manifest (recomp/CMakeLists.txt).
GAME_SOURCE_LAUNCHER_FILES = ('launcher/native.manifest', 'launcher/Assets/game-icon.rc',
                              'launcher/Assets/app-icon.ico')
PACKAGE_NOTICES = ('LICENSE', 'NOTICE.md', 'PATCH_NOTES.md')
# Besides the single-file launcher and its bridge, a published launcher carries these.
LAUNCHER_EXTRAS = ('Assets/', 'examples/', 'MODDING.md')


def verify_platform_package(path, tag, prerelease, source, platform):
    spec = PLATFORMS[platform]
    windows = platform == 'win-x64'
    prefix = platform_package_name(tag, platform)[:-len('.zip')] + '/'
    game_name = spec['source']
    with zipfile.ZipFile(path) as archive:
        members = entries(archive)
        if any(not name.startswith(prefix) for name in members):
            raise ValueError('Platform package files must sit in its top folder.')
        names = {name[len(prefix):] for name in members}
        required = {spec['identity'], game_name, spec['launcher'], spec['bridge'], *spec['helpers'],
                    *PACKAGE_NOTICES}
        if platform in UPDATABLE:
            required.add('package-manifest.json')
        if windows:
            required |= {'THIRD-PARTY-NOTICES.txt', *WINDOWS_DOCUMENTS,
                         'network-server/server-manifest.json'}
        if platform in RECOMPLAUNCHER_PLATFORMS:
            required.add(RECOMPLAUNCHER_MANIFEST)
        if not required <= names:
            raise ValueError('Incomplete platform package: ' + ', '.join(sorted(required - names)))
        allowed = ('LICENSES/', *LAUNCHER_EXTRAS, *(('network-server/',) if windows else ()))
        extra = {n for n in names - required if not n.startswith(allowed)}
        if extra:
            raise ValueError('Platform package holds more than the launcher build: ' + ', '.join(sorted(extra)[:8]))
        # The launcher finds its root and its build by these files.
        foreign = {'native-build.json', 'CMakeLists.txt', 'build-inputs-file2.zip',
                   'release.json' if windows else 'distribution.json'}
        for name in names:
            if private_member(name):
                raise ValueError('Private game content in platform package: ' + name)
            if PurePosixPath(name).name in foreign:
                raise ValueError('Platform package must not look like another layout: ' + name)
        if not windows and not (members[prefix + spec['launcher']].external_attr >> 16) & 0o100:
            raise ValueError('Platform package launcher is not executable.')
        identity = json.loads(archive.read(prefix + spec['identity']).decode('utf-8-sig'))
        expected = {'platform': platform, 'releaseTag': tag,
                    'version': options(tag, prerelease, 'validate-only')['version'],
                    'prerelease': prerelease, 'revision': source, 'gameSource': game_name,
                    'gameSourceSha256': hashlib.sha256(archive.read(prefix + game_name)).hexdigest()}
        expected.update({'format': 2, 'updateFormat': 2, 'installMode': 'local-build',
                         'layout': 'self-contained-single-file', 'source': UPDATE_SOURCE} if windows else
                        {'format': 1, 'layout': 'launcher-and-game-source'})
        if platform == 'linux-x64':
            expected.update({'updateFormat': 2, 'source': UPDATE_SOURCE})
        if any(identity.get(key) != value for key, value in expected.items()):
            raise ValueError('Platform package release identity mismatch.')
        if platform in UPDATABLE:
            listing = json.loads(archive.read(prefix + 'package-manifest.json').decode('utf-8-sig'))
            listed = {}
            for item in listing:
                if item['path'] in listed or item['path'] not in names:
                    raise ValueError('Invalid package inventory member: ' + item['path'])
                listed[item['path']] = item
                data = archive.read(prefix + item['path'])
                if hashlib.sha256(data).hexdigest() != item['sha256'] or len(data) != item['bytes']:
                    raise ValueError('Package inventory mismatch: ' + item['path'])
            if set(listed) | {'package-manifest.json'} != names:
                raise ValueError('Package inventory does not list every file.')
        if platform in RECOMPLAUNCHER_PLATFORMS:
            starter = json.loads(archive.read(prefix + RECOMPLAUNCHER_MANIFEST).decode('utf-8-sig'))
            if starter.get('format') != 1 or spec['launcher'] not in starter.get('start', {}).get('program', []):
                raise ValueError('recomplauncher.json does not start the packaged launcher.')
        with zipfile.ZipFile(io.BytesIO(archive.read(prefix + game_name))) as game:
            inner = {n for n in game.namelist() if not n.endswith('/')}
            missing = {'CMakeLists.txt', spec['build']} - inner
            if missing:
                raise ValueError(game_name + ' is missing ' + ', '.join(sorted(missing)))
            if any(private_member(n) for n in inner):
                raise ValueError('Private game content in ' + game_name)
            if any(n.split('/')[0] in ('docs', 'launcher') and n not in GAME_SOURCE_LAUNCHER_FILES for n in inner):
                raise ValueError(game_name + ' holds more than the game build needs.')


def game_source(root, source, target, when):
    """This commit's source without docs, launcher source and release tooling.

    Every entry gets the time `when` (see _zip_time) in place of the commit time git writes.
    """
    raw = target.with_name(target.name + '.git-archive')
    run('git', 'archive', '--format=zip', '-o', str(raw), source, '--', '.',
        *(':!' + path for path in GAME_SOURCE_EXCLUDE), cwd=root)
    try:
        with zipfile.ZipFile(raw) as original, zipfile.ZipFile(target, 'x') as archive:
            for item in original.infolist():
                info = zipfile.ZipInfo(item.filename, when)
                if item.external_attr >> 16:  # git records a mode for executables only
                    info.create_system, info.external_attr = item.create_system, item.external_attr
                elif item.is_dir():
                    info.create_system, info.external_attr = 3, (stat.S_IFDIR | 0o755) << 16 | 0x10
                else:
                    info.create_system, info.external_attr = 3, (stat.S_IFREG | 0o644) << 16
                info.compress_type = zipfile.ZIP_DEFLATED
                archive.writestr(info, original.read(item), compresslevel=9)
            for name in GAME_SOURCE_LAUNCHER_FILES:
                data = subprocess.run(['git', 'show', f'{source}:{name}'], cwd=root, capture_output=True,
                                      check=True).stdout
                zip_member(archive, name, data, False, when)
    finally:
        raw.unlink(missing_ok=True)


def server_files(server):
    """The source-only network server, each file checked against its manifest."""
    server = server.resolve()
    manifest = json.loads((server / 'server-manifest.json').read_text(encoding='utf-8-sig'))
    if (manifest.get('format') != 2 or manifest.get('runtime') != 'external-python' or
            manifest.get('architecture') != 'win-x64'):
        raise ValueError('Unsupported server manifest.')
    files, seen = [], set()
    for entry in manifest['files']:
        relative = str(entry['path'])
        parts = PurePosixPath(relative).parts
        if (not relative or relative.startswith('/') or '\\' in relative or ':' in relative or
                any(p in ('.', '..') for p in parts) or relative.casefold() in seen):
            raise ValueError('Invalid server package path: ' + relative)
        seen.add(relative.casefold())
        if (set(parts) & {'vendor', 'python', 'wheels', 'dependency-sources', '__pycache__'} or
                PurePosixPath(relative).suffix.lower() in ('.exe', '.dll', '.pyd', '.pyc', '.whl', '.db')):
            raise ValueError('Server package must contain source and setup documents only: ' + relative)
        data = (server / relative).read_bytes()
        if hashlib.sha256(data).hexdigest() != entry['sha256']:
            raise ValueError('Server package verification failed: ' + relative)
        files.append(('network-server/' + relative, data))
    files.append(('network-server/server-manifest.json', (server / 'server-manifest.json').read_bytes()))
    return files


def windows_documents(root, repository, source):
    """README/REQUIREMENTS with links into the source tree pointed at this commit online."""
    files = []
    for name in WINDOWS_DOCUMENTS:
        data = (root / name).read_bytes()
        if name.endswith('.md'):
            text = data.decode('utf-8-sig').replace('(network/server/SETUP.md)', '(network-server/README.md)')
            text = re.sub(r'\]\((docs/[^)]+)\)',
                          lambda m: f'](https://github.com/{repository}/blob/{source}/{m[1]})', text)
            data = text.encode('utf-8')
        files.append((name, data))
    notices = []
    for path in sorted((root / 'LICENSES').glob('*')):
        if path.is_file():
            notices += ['===== ' + path.name + ' =====', path.read_text(encoding='utf-8-sig')]
    notices += ['===== Corresponding source =====',
                f'https://github.com/{repository}/archive/{source}.tar.gz',
                'build-inputs.zip holds the game source; the launcher downloads the build tools and',
                'dependencies from their official releases, checked against pinned SHA-256 digests',
                '(tools/windows/build.py), when it compiles the game.', '']
    files.append(('THIRD-PARTY-NOTICES.txt', '\n'.join(notices).encode('utf-8')))
    return files


def package_platform(root, work, platform, launcher, server=None):
    """One platform's package: the single-file launcher and the game source archive at this commit."""
    if platform not in PLATFORMS:
        raise ValueError('Unknown platform: ' + platform)
    opts = requested_options()
    source = release_source(root, opts)
    # Every package (Windows, Linux and the AppImage made from it) ships PATCH_NOTES.md, and its
    # launcher embeds the same file: the notes are this release's, checked here as in prepare.
    release_notes(root)
    spec = PLATFORMS[platform]
    windows = platform == 'win-x64'
    if windows and server is None:
        raise ValueError('The Windows package needs the network server source (--server).')
    launcher = launcher.resolve()
    for name in (spec['launcher'], spec['bridge'], *spec['helpers']):
        if not (launcher / name).is_file():
            raise ValueError('Published launcher is missing ' + name)
    loose = [p.name for p in launcher.iterdir() if p.suffix in ('.dll', '.so', '.dylib') and p.name != spec['bridge']]
    if loose:
        raise ValueError('Publish the launcher as a single file (PublishSingleFile); found ' + ', '.join(sorted(loose)[:4]))
    work.mkdir(parents=True, exist_ok=False)
    name = platform_package_name(opts['tag'], platform)
    prefix = name[:-len('.zip')] + '/'
    game = work / spec['source']
    when = _zip_time(int(run('git', 'show', '-s', '--format=%ct', source, cwd=root)))
    game_source(root, source, game, when)
    repository = os.environ['GITHUB_REPOSITORY']
    files = []  # (path in the package, bytes, executable)
    for path in sorted(launcher.rglob('*')):
        if path.is_symlink() or not (path.is_file() or path.is_dir()):
            raise ValueError('Published launcher may contain only regular files: ' + str(path))
        relative = path.relative_to(launcher).as_posix()
        # The repository's notices are used, and its licences where it has the same file
        # (publish-windows.ps1 also copies the runtime licences the repository ships).
        repository_copy = relative in PACKAGE_NOTICES or (
            relative.startswith('LICENSES/') and (root / relative).is_file())
        if path.is_file() and not repository_copy:
            files.append((relative, path.read_bytes(), bool(path.stat().st_mode & 0o111)))
    files.append((spec['source'], game.read_bytes(), False))
    for notice in PACKAGE_NOTICES:
        files.append((notice, (root / notice).read_bytes(), False))
    for path in sorted((root / 'LICENSES').rglob('*')):
        if path.is_file():
            files.append((path.relative_to(root).as_posix(), path.read_bytes(), False))
    identity = {'releaseTag': opts['tag'], 'version': opts['version'], 'prerelease': opts['prerelease'],
                'platform': platform, 'revision': source, 'repository': repository,
                'launcher': spec['launcher'], 'gameBuild': spec['build'],
                'gameSource': spec['source'], 'gameSourceSha256': sha(game)}
    if windows:
        files += [(n, data, False) for n, data in windows_documents(root, repository, source)]
        files += [(n, data, False) for n, data in server_files(server)]
        identity = {'format': 2, 'updateFormat': 2, 'installMode': 'local-build',
                    'layout': 'self-contained-single-file', 'selfContained': True,
                    'source': UPDATE_SOURCE, **identity,
                    'bundledServer': False, 'serverSourceBundled': True, 'serverRuntime': 'external-python',
                    'automaticServerSetup': True, 'automaticCompilerSetup': True,
                    'validation': {'gameBuildInCi': False, 'gameplayRerun': False, 'pending': True}}
    else:
        identity = {'format': 1, 'layout': 'launcher-and-game-source', **identity}
        if platform == 'linux-x64':  # the launcher updates itself from this repository's releases
            identity.update(updateFormat=2, source=UPDATE_SOURCE)
            files.append((RECOMPLAUNCHER_MANIFEST, (root / RECOMPLAUNCHER_MANIFEST).read_bytes(), False))
    files.append((spec['identity'], (json.dumps(identity, indent=2) + '\n').encode(), False))
    if platform in UPDATABLE:
        listing = [{'path': n, 'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
                   for n, data, _ in files]
        files.append(('package-manifest.json', (json.dumps(listing, indent=2) + '\n').encode(), False))
    seen = set()
    package = work / name
    with zipfile.ZipFile(package, 'x') as archive:
        for relative, data, executable in files:
            if relative.casefold() in seen:
                raise ValueError('Duplicate package file: ' + relative)
            seen.add(relative.casefold())
            zip_member(archive, prefix + relative, data, executable, when)
    game.unlink()
    verify_platform_package(package, opts['tag'], opts['prerelease'], source, platform)
    (work / (name + '.sha256')).write_text(sha(package) + '  ' + name + '\n', encoding='ascii')
    print(json.dumps({'package': name, 'sha256': sha(package), 'source': source}))


def package_files(package):
    """A verified platform package's files below its top folder: {path: (bytes, executable)}."""
    with zipfile.ZipFile(package) as archive:
        members = entries(archive)
        prefix = PurePosixPath(next(iter(members))).parts[0] + '/'
        return {name[len(prefix):]: (archive.read(name), bool((info.external_attr >> 16) & 0o100))
                for name, info in members.items()}


def squashfs_offset(data):
    """Where a type-2 AppImage's file system starts: the end of its runtime's ELF section table."""
    if data[:4] != b'\x7fELF' or data[4] != 2 or data[8:11] != b'AI\x02':
        raise ValueError('Not a 64-bit type-2 AppImage.')
    (section_table,) = struct.unpack_from('<Q', data, 0x28)
    entry_size, count = struct.unpack_from('<HH', data, 0x3A)
    return section_table + entry_size * count


def package_appimage(root, work, runtime):
    """The Linux AppImage for RecompLauncher, made from the verified Linux package in `work`."""
    opts = requested_options()
    platform = APPIMAGE_PLATFORM
    package = work / platform_package_name(opts['tag'], platform)
    if not package.is_file():
        raise ValueError('Package the Linux zip first: ' + package.name)
    files = package_files(package)
    revision = json.loads(files[PLATFORMS[platform]['identity']][0])['revision']
    verify_platform_package(package, opts['tag'], opts['prerelease'], revision, platform)
    loader = runtime.read_bytes()
    if hashlib.sha256(loader).hexdigest() != APPIMAGE_RUNTIME['sha256']:
        raise ValueError('The AppImage runtime is not the pinned release: ' + APPIMAGE_RUNTIME['url'])
    mksquashfs = shutil.which('mksquashfs')
    if mksquashfs is None:
        raise ValueError('Building the AppImage needs mksquashfs (squashfs-tools).')
    name = appimage_name(opts['tag'])
    image, appdir, payload = work / name, work / 'AppDir', work / (name + '.squashfs')
    appdir.mkdir()
    try:
        for relative, (data, executable) in files.items():
            path = appdir / 'usr/bin' / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            path.chmod(0o755 if executable else 0o644)
        icon = subprocess.run(['git', 'show', f'{revision}:{APPIMAGE_ICON}'], cwd=root, capture_output=True,
                              check=True).stdout
        for relative, data, mode in (('AppRun', APPRUN.encode(), 0o755),
                                     ('re-outbreak-enhanced.desktop', DESKTOP_ENTRY.encode(), 0o644),
                                     ('re-outbreak-enhanced.png', icon, 0o644), ('.DirIcon', icon, 0o644),
                                     (RECOMPLAUNCHER_MANIFEST, files[RECOMPLAUNCHER_MANIFEST][0], 0o644)):
            (appdir / relative).write_bytes(data)
            (appdir / relative).chmod(mode)
        when = run('git', 'show', '-s', '--format=%ct', revision, cwd=root)
        # The same files and times give the same image: owner root, no extended attributes.
        run(mksquashfs, str(appdir), str(payload), '-noappend', '-comp', 'zstd', '-all-root', '-no-xattrs',
            '-all-time', when, '-mkfs-time', when, '-no-progress')
        with image.open('xb') as out:
            out.write(loader)
            out.write(payload.read_bytes())
        image.chmod(0o755)
    finally:
        shutil.rmtree(appdir, ignore_errors=True)
        payload.unlink(missing_ok=True)
    verify_appimage(image, package)
    (work / (name + '.sha256')).write_text(sha(image) + '  ' + name + '\n', encoding='ascii')
    print(json.dumps({'appimage': name, 'sha256': sha(image)}))


def verify_appimage(image, package, executable=True):
    """The AppImage holds exactly the Linux package's files, on the pinned runtime.

    executable=False skips the file mode: workflow artifacts and release assets carry none,
    so a downloaded AppImage is never marked executable (players mark it themselves).
    """
    data = image.read_bytes()
    offset = squashfs_offset(data)
    if hashlib.sha256(data[:offset]).hexdigest() != APPIMAGE_RUNTIME['sha256']:
        raise ValueError('The AppImage runtime is not the pinned release.')
    if data[offset:offset + 4] != b'hsqs':
        raise ValueError('The AppImage holds no SquashFS file system.')
    if executable and not image.stat().st_mode & 0o100:
        raise ValueError('The AppImage is not executable.')
    unsquashfs = shutil.which('unsquashfs')
    if unsquashfs is None:
        raise ValueError('Checking the AppImage needs unsquashfs (squashfs-tools).')
    expected = package_files(package)
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(temporary) / 'AppDir'
        run(unsquashfs, '-no-xattrs', '-no-progress', '-offset', str(offset), '-dest', str(folder), str(image))
        found = {}
        for path in folder.rglob('*'):
            if path.is_symlink() or not (path.is_file() or path.is_dir()):
                raise ValueError('The AppImage may hold only regular files: ' + path.name)
            if path.is_file():
                found[path.relative_to(folder).as_posix()] = path
        inside = {name[len('usr/bin/'):]: path for name, path in found.items() if name.startswith('usr/bin/')}
        if set(found) - {'usr/bin/' + name for name in inside} != set(APPIMAGE_ROOT_FILES):
            raise ValueError('The AppImage holds more or less than the Linux package and its AppDir files.')
        if set(inside) != set(expected):
            raise ValueError('The AppImage files differ from the Linux package: ' +
                             ', '.join(sorted(set(inside) ^ set(expected))[:8]))
        for name, (content, executable) in expected.items():
            if inside[name].read_bytes() != content or bool(inside[name].stat().st_mode & 0o100) != executable:
                raise ValueError('The AppImage file differs from the Linux package: ' + name)
        if found['AppRun'].read_text() != APPRUN or not found['AppRun'].stat().st_mode & 0o100:
            raise ValueError('The AppImage does not start the launcher (AppRun).')
        manifest = found[RECOMPLAUNCHER_MANIFEST].read_bytes()
        if manifest != expected[RECOMPLAUNCHER_MANIFEST][0] or not any(
                str(p).endswith('.AppImage') for p in json.loads(manifest).get('start', {}).get('program', [])):
            raise ValueError('The AppImage recomplauncher.json does not start the AppImage.')


def _zip_time(seconds):
    """A ZIP entry time a day before `seconds` (the commit time).

    ZIP stores a time without a time zone, and unzip tools read it as local time. A time
    written in UTC is then hours in the future west of UTC, and builds of such files never
    finish (ninja: "manifest 'build.ninja' still dirty"). A day earlier is in the past in
    every time zone (UTC-12 to UTC+14).
    """
    seconds = max(seconds - 86400, 315532800)  # ZIP cannot store dates before 1980,
    return time.gmtime(seconds - seconds % 2)[:6]  # and counts seconds in steps of two.


def attach(work, extra, platforms, appimage=True):
    """Add the Linux/macOS packages, re-verified, to the Windows release plan.

    With linux-x64, its AppImage for RecompLauncher too (appimage=False only for tests that
    cannot run squashfs-tools)."""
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
        if platform == APPIMAGE_PLATFORM and appimage:
            image = extra / appimage_name(opts['tag'])
            image_checksum = extra / (image.name + '.sha256')
            if not image.is_file() or not image_checksum.is_file():
                raise ValueError('Missing AppImage: ' + image.name)
            if image_checksum.read_text(encoding='ascii') != sha(image) + '  ' + image.name + '\n':
                raise ValueError('AppImage checksum mismatch: ' + image.name)
            # Downloaded from the package job's artifact, which drops the executable bit.
            verify_appimage(image, package, executable=False)
            expected |= {image.name, image_checksum.name}
    found = {p.name for p in extra.iterdir()} if extra.is_dir() else set()
    if found != expected:
        raise ValueError('Unexpected platform release files: ' + ', '.join(sorted(found ^ expected)))
    for name in sorted(expected):
        if (assets / name).exists():
            raise ValueError('Release asset already exists: ' + name)
        shutil.copyfile(extra / name, assets / name)
    opts['assets'] = [{'name': p.name, 'sha256': sha(p)} for p in sorted(assets.iterdir())]
    opts['platforms'] = [*opts.get('platforms', []), *platforms]
    write_json(work / 'release-plan.json', opts)
    if names:
        with (work / 'release-notes.md').open('a', encoding='utf-8') as notes:
            notes.write(f'\n{" and ".join(names)}: extract the zip and run Outbreak.Launcher '
                        '(see docs/LINUX.md).\n')
            if appimage and APPIMAGE_PLATFORM in platforms:
                notes.write(f'\nRecompLauncher installs {appimage_name(opts["tag"])} on Linux and the Windows '
                            'zip on Windows (see docs/RECOMPLAUNCHER.md).\n')
    print(json.dumps({'assets': [a['name'] for a in opts['assets']]}))


def prepare(root, work):
    """Check the requested release before any package is built."""
    opts = requested_options()
    source = release_source(root, opts)
    notes = release_notes(root)  # before anything is built: the notes are PATCH_NOTES.md
    check_notes_are_new(notes, os.environ['GITHUB_REPOSITORY'], opts)
    work.mkdir(parents=True, exist_ok=False)
    opts.update(repository=os.environ['GITHUB_REPOSITORY'], source=source)
    write_json(work / 'options.json', opts)
    print(json.dumps({'tag': opts['tag'], 'source': source, 'publication': opts['publication']}))


# The text finalize appends to the notes; what comes before it in a release's body is its notes.
BUILT_FROM = '\n\nBuilt from `'
VERSION_HEADING = re.compile(r'^#{1,6}\s+v?\d+\.\d+\.\d+', re.MULTILINE)


def patch_notes(root):
    """PATCH_NOTES.md, the next release's notes and nothing else, or None when it is missing or empty."""
    path = root / 'PATCH_NOTES.md'
    if not path.is_file():
        return None
    return path.read_text(encoding='utf-8').replace('\r\n', '\n').strip() or None


def release_notes(root):
    """The release's notes: the whole of PATCH_NOTES.md, which the launcher's Patch notes window
    also shows under its own version. Rewritten for each release; the GitHub release and the
    launcher add the version, so the file has no version headings."""
    notes = patch_notes(root)
    if notes is None:
        raise ValueError("PATCH_NOTES.md is empty: write this release's notes in it, then run again.")
    heading = VERSION_HEADING.search(notes)
    if heading:
        raise ValueError(f"PATCH_NOTES.md holds only this release's notes, without version headings "
                         f"(found '{heading[0]}'): the release and the launcher add the version.")
    return notes


def published_with(notes, repo, tag):
    """The tag of the newest published release (other than this tag) if its notes are these, else None."""
    for item in api(f'repos/{repo}/releases?per_page=20') or []:
        if item.get('draft') or item.get('tag_name') == tag:
            continue
        body = (item.get('body') or '').replace('\r\n', '\n')
        return item['tag_name'] if body.split(BUILT_FROM, 1)[0].strip() == notes else None
    return None


def check_notes_are_new(notes, repo, opts):
    """PATCH_NOTES.md is rewritten for every release: notes identical to the last release's were
    forgotten. A publish run stops; a validate-only run warns and goes on."""
    try:
        repeated = published_with(notes, repo, opts['tag'])
    except (RuntimeError, OSError, ValueError, KeyError) as error:
        if opts['publication'] == 'publish':
            raise ValueError(f'Could not compare PATCH_NOTES.md with the last release: {error}') from error
        print(f'::warning::Could not compare PATCH_NOTES.md with the last release: {error}')
        return
    if repeated:
        message = (f"PATCH_NOTES.md still holds the notes published with {repeated}: "
                   "rewrite it with this release's notes, then run again.")
        if opts['publication'] == 'publish':
            raise ValueError(message)
        print('::warning::' + message + ' (validate-only run: continuing)')


def finalize(work, extra, root=None):
    """Start the release plan with the verified Windows package."""
    opts = json.loads((work / 'options.json').read_text())
    assets = work / 'assets'
    assets.mkdir()
    name = platform_package_name(opts['tag'], 'win-x64')
    package, checksum = extra / name, extra / (name + '.sha256')
    if not package.is_file() or checksum.read_text(encoding='ascii') != sha(package) + '  ' + name + '\n':
        raise ValueError('Missing or changed Windows package: ' + name)
    verify_platform_package(package, opts['tag'], opts['prerelease'], opts['source'], 'win-x64')
    for path in (package, checksum):
        shutil.copyfile(path, assets / path.name)
    opts['platforms'] = ['win-x64']
    opts['assets'] = [{'name': p.name, 'sha256': sha(p)} for p in sorted(assets.iterdir())]
    write_json(work / 'release-plan.json', opts)
    notes = release_notes(root or Path.cwd())
    # v1.x launchers warn that the game is compiled again after this update.
    notes += (f'{BUILT_FROM}{opts["source"]}`. Each package holds the launcher and the game source '
              'for this version: Import your disc and the launcher compiles the game on your computer. '
              'No game build is included. Windows: extract the zip and run Outbreak.Launcher.exe; '
              'the launcher downloads its build tools the first time. The launcher and packages are '
              'built and checked in CI; game compilation and gameplay are not rerun by this workflow.\n\n'
              + '<!-- reo:requires-rebuild -->\n')
    (work / 'release-notes.md').write_text(notes, encoding='utf-8')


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
    notes = (work / 'release-notes.md').read_text(encoding='utf-8')
    existing = releases_for_tag(repo, tag)
    if any(not r['draft'] for r in existing):
        raise ValueError(f'{tag} is already published; prepare a new version instead.')
    if len(existing) > 1:
        raise ValueError(f'{len(existing)} draft releases use {tag}; delete all but one, then run again.')
    if existing:
        # A draft left by an earlier run that stopped (for example before verification): its
        # files are replaced, and the notes and settings are set below.
        print(f'Reusing the draft release for {tag}.')
        run('gh', 'release', 'upload', tag, '--repo', repo, '--clobber', *files)
    else:
        run('gh', 'release', 'create', tag, '--repo', repo, '--verify-tag', '--target', opts['source'],
            '--title', 'RE: Outbreak Enhanced ' + tag, '--draft', '--notes-file', str(work / 'release-notes.md'), *files)
        existing = releases_for_tag(repo, tag)
        if len(existing) != 1:
            raise ValueError(f'The new draft release for {tag} was not found.')
    release = api(f'repos/{repo}/releases/{existing[0]["id"]}')
    remote = {a['name']: a for a in release['assets']}
    for asset in opts['assets']:
        if remote.get(asset['name'], {}).get('digest') != 'sha256:' + asset['sha256']:
            raise ValueError('Uploaded asset verification failed; release remains a draft.')
    # Configure draft prereleases too; stable releases become Latest only when published.
    api(f'repos/{repo}/releases/{release["id"]}', 'PATCH',
        {'name': 'RE: Outbreak Enhanced ' + tag, 'body': notes,
         'prerelease': opts['prerelease'], 'draft': opts['publication'] != 'publish',
         'make_latest': 'false' if opts['prerelease'] or opts['publication'] != 'publish' else 'true'})
    print(release['html_url'])


def releases_for_tag(repo, tag):
    """Every release, drafts included, made for this tag.

    GET releases/tags/<tag> never returns a draft (it answers 404), so the list is searched.
    """
    found = []
    for page in range(1, 21):
        batch = api(f'repos/{repo}/releases?per_page=100&page={page}') or []
        found += [r for r in batch if r.get('tag_name') == tag]
        if len(batch) < 100:
            break
    return found


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', choices=('prepare', 'package', 'appimage', 'finalize', 'attach', 'tag', 'publish'))
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--root', type=Path, default=Path.cwd())
    parser.add_argument('--platform', action='append', default=[],
                        help='package: the platform to package; attach: a platform package to require')
    parser.add_argument('--launcher', type=Path, help='package: the published launcher folder')
    parser.add_argument('--server', type=Path, help='package win-x64: the exported network server source')
    parser.add_argument('--runtime', type=Path,
                        help='appimage: the AppImage type-2 runtime (APPIMAGE_RUNTIME url, checked by SHA-256)')
    parser.add_argument('--from', dest='extra', type=Path,
                        help='finalize: folder of the Windows package; attach: folder of platform packages')
    args = parser.parse_args()
    if args.command == 'prepare':
        prepare(args.root.resolve(), args.work.resolve())
    elif args.command == 'package':
        if len(args.platform) != 1 or args.launcher is None:
            parser.error('package needs one --platform and --launcher')
        package_platform(args.root.resolve(), args.work.resolve(), args.platform[0], args.launcher, args.server)
    elif args.command == 'appimage':
        if args.runtime is None:
            parser.error('appimage needs --runtime')
        package_appimage(args.root.resolve(), args.work.resolve(), args.runtime.resolve())
    elif args.command == 'attach':
        if args.extra is None:
            parser.error('attach needs --from')
        attach(args.work.resolve(), args.extra.resolve(), args.platform)
    elif args.command == 'finalize':
        if args.extra is None:
            parser.error('finalize needs --from')
        finalize(args.work.resolve(), args.extra.resolve(), args.root.resolve())
    elif args.command == 'tag':
        create_tag(args.work.resolve())
    else:
        publish(args.work.resolve())

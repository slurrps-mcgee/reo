import hashlib
import io
import stat
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import release


def zipped(files):
    output = io.BytesIO()
    with zipfile.ZipFile(output, 'w') as archive:
        for name, data in files.items():
            archive.writestr(name, data)
    return output.getvalue()


def inventory(files):
    return [{'path': name, 'sha256': hashlib.sha256(value).hexdigest(), 'bytes': len(value)}
            for name, value in files.items()]


def player_package(tag, source):
    dist = {'version': '1.0.20', 'releaseTag': tag, 'prerelease': True, 'revision': source}
    files = {name: b'fixture' for name in ('Outbreak.Launcher.exe', 'XINPUT1_4.dll', 'reo-movie-check.exe',
                                         'THIRD-PARTY-NOTICES.txt', 'network-server/server-manifest.json')}
    files['recomplauncher.json'] = (Path(__file__).resolve().parents[2] / 'recomplauncher.json').read_bytes()
    for game, archive_name, kit_key, input_key in (
            ('file1', 'build-inputs.zip', 'kitSha256', 'inputsSha256'),
            ('file2', 'build-inputs-file2.zip', 'file2KitSha256', 'file2InputsSha256')):
        sources = {'source/runtime/test.h': b'verified source'}
        manifest = json.dumps({'format': 1, 'architecture': 'win-x64', 'toolchain': 'llvm-mingw',
                               'elfSha256': release.ELFS[game], 'files': inventory(sources)}).encode()
        files[archive_name] = zipped({**sources, 'build-kit.json': manifest})
        dist[kit_key] = hashlib.sha256(manifest).hexdigest()
        dist[input_key] = hashlib.sha256(files[archive_name]).hexdigest()
    files['distribution.json'] = json.dumps(dist).encode()
    return zipped({**files, 'package-manifest.json': json.dumps(inventory(files)).encode()})


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.addCleanup(self.directory.cleanup)

    def test_stable_and_prerelease_identity(self):
        self.assertEqual(release.options('v1.0.20-rc3', True, 'validate-only')['version'], '1.0.20')
        self.assertFalse(release.options('v1.0.20', False, 'publish')['prerelease'])
        for tag, kind in [('v1.0.20-rc3', False), ('v1.0.20', True), ('v01.0.20', False),
                          ('v1.0.20; echo secret', True), ('../rc3', True), ('v1.0.20\n', False)]:
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                release.options(tag, kind, 'publish')
        for publication in ('automatic', 'draft'):
            with self.subTest(publication=publication), self.assertRaises(ValueError):
                release.options('v1.0.20', False, publication)

    def test_releases_are_manual_and_pushed_tags_are_refused(self):
        for event, ref in (('push', 'refs/tags/v2.0.0-rc1'), ('push', 'refs/heads/main'),
                           ('pull_request', 'refs/pull/1/merge'), ('schedule', 'refs/heads/main')):
            with self.subTest(event=event), patch.dict(os.environ, {
                    'GITHUB_EVENT_NAME': event, 'GITHUB_REF': ref, 'RELEASE_TAG': 'v2.0.0-rc1',
                    'PRERELEASE': 'true', 'PUBLISH': 'true'}), self.assertRaisesRegex(ValueError, 'manual'):
                release.requested_options()
        # A manual run is a dry run unless publishing was explicitly requested.
        manual = {'GITHUB_EVENT_NAME': 'workflow_dispatch', 'RELEASE_TAG': 'v1.0.20-rc3', 'PRERELEASE': 'true'}
        for requested, publication in ((None, 'validate-only'), ('false', 'validate-only'), ('', 'validate-only'),
                                       ('true', 'publish')):
            environment = {**manual, **({} if requested is None else {'PUBLISH': requested})}
            with self.subTest(publish=requested), patch.dict(os.environ, environment, clear=False):
                if requested is None:
                    os.environ.pop('PUBLISH', None)
                self.assertEqual(release.requested_options()['publication'], publication)

    def test_input_repository_defaults_to_this_repository_and_is_validated(self):
        with patch.dict(os.environ, {'GITHUB_REPOSITORY': 'owner/repo', 'INPUTS_REPOSITORY': ''}):
            self.assertEqual(release.inputs_repository(), 'owner/repo')
        with patch.dict(os.environ, {'GITHUB_REPOSITORY': 'owner/repo', 'INPUTS_REPOSITORY': 'Upstream/reo'}):
            self.assertEqual(release.inputs_repository(), 'Upstream/reo')
        for bad in ('upstream', 'a/b/c', '../x', 'owner/re po', 'owner/repo;rm', '-owner/repo', 'owner/..'):
            with self.subTest(repo=bad), patch.dict(os.environ, {'GITHUB_REPOSITORY': 'owner/repo',
                                                                 'INPUTS_REPOSITORY': bad}), \
                    self.assertRaises(ValueError):
                release.inputs_repository()

    def test_reuse_refuses_changed_game_sources_and_recipes(self):
        release.check_reuse(['launcher/OnlineOptions.cs', '.github/workflows/release.yml',
                             'docs/CI.md', 'network/server/native/protocol.py', 'tools/release/release.py'])
        for name in ['runtime/new.h', 'recomp/config/extra_functions.csv', 'network/native/new.cpp',
                     'third_party/PS2Recomp', 'third_party/patches/new.patch', 'deps/elfio/header.hpp',
                     'CMakeLists.txt', '.gitmodules', 'tools/local_build/generate_game.py',
                     'tools/parallel_gs_backend/resident_gs/gs_renderer.cpp']:
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, 'Refresh and validate'):
                release.check_reuse([name])

    def test_archive_hashes_paths_and_inventory(self):
        files = {'source/runtime/test.h': b'checked source\n'}
        listing = inventory(files)
        with zipfile.ZipFile(io.BytesIO(zipped({**files, 'build-kit.json': b'{}'}))) as archive:
            release.verify_files(archive, listing, 'build-kit.json')
        for content in [{**files, 'extra': b'unlisted', 'build-kit.json': b'{}'},
                        {'source/runtime/test.h': b'edited', 'build-kit.json': b'{}'},
                        {'../escape': b'x', 'build-kit.json': b'{}'},
                        {'FILE': b'x', 'file': b'x', 'build-kit.json': b'{}'},
                        {'C:/file': b'x', 'build-kit.json': b'{}'}]:
            with self.subTest(names=list(content)), self.assertRaises(ValueError):
                with zipfile.ZipFile(io.BytesIO(zipped(content))) as archive:
                    release.verify_files(archive, listing, 'build-kit.json')

    def test_game_edition_and_private_content(self):
        for game in ('file1', 'file2'):
            files = {'source/runtime/check.h': b'source'}
            manifest = {'format': 1, 'architecture': 'win-x64', 'toolchain': 'llvm-mingw',
                        'elfSha256': release.ELFS[game], 'files': inventory(files)}
            kit = self.root / (game + '.zip')
            kit.write_bytes(zipped({**files, 'build-kit.json': json.dumps(manifest).encode()}))
            release.verify_kit(kit, self.root / 'manifest.json', game)
            with self.assertRaises(ValueError):
                release.verify_kit(kit, self.root / 'manifest.json', 'file2' if game == 'file1' else 'file1')
            files['game.elf'] = b'private'
            manifest['files'] = inventory(files)
            kit.write_bytes(zipped({**files, 'build-kit.json': json.dumps(manifest).encode()}))
            with self.assertRaisesRegex(ValueError, 'Private'):
                release.verify_kit(kit, self.root / 'manifest.json', game)

    def test_unapplied_sdk_patch_or_missing_pause_now_in_kit_is_refused(self):
        patch_path = 'source/third_party/patches/ps2recomp/0120-audio-paused-voice-drains-only-accepted-pcm.patch'
        patch_bytes = (
            b'diff --git a/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.h '
            b'b/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.h\n'
            b'--- a/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.h\n'
            b'+++ b/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.h\n'
            b'@@ -1,1 +1,2 @@\n'
            b' void drain(uint32_t voice);\n'
            b'+void pauseNow(uint32_t voice, bool paused);\n'
            b'diff --git a/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.cpp '
            b'b/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.cpp\n'
            b'--- a/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.cpp\n'
            b'+++ b/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.cpp\n'
            b'@@ -1,1 +1,2 @@\n'
            b' void drain(uint32_t voice) {}\n'
            b'+void pauseNow(uint32_t voice, bool paused) {}\n'
        )
        cri_h = 'source/third_party/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.h'
        cri_cpp = 'source/third_party/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/CriAudio.cpp'
        audio_h = 'source/recomp/overrides/reo_audio.h'
        unpatched = {
            patch_path: patch_bytes,
            audio_h: b'ps2_cri_audio::pauseNow(handle, on == 1u);\n',
            cri_h: b'void drain(uint32_t voice);\n',
            cri_cpp: b'void drain(uint32_t voice) {}\n',
        }
        manifest = {'format': 1, 'architecture': 'win-x64', 'toolchain': 'llvm-mingw',
                    'elfSha256': release.ELFS['file1'], 'files': inventory(unpatched)}
        kit = self.root / 'unpatched.zip'
        kit.write_bytes(zipped({**unpatched, 'build-kit.json': json.dumps(manifest).encode()}))
        with self.assertRaisesRegex(ValueError, 'Unapplied SDK patch'):
            release.verify_kit(kit, self.root / 'manifest.json', 'file1')
        patched = {
            **unpatched,
            cri_h: b'void drain(uint32_t voice);\nvoid pauseNow(uint32_t voice, bool paused);\n',
            cri_cpp: b'void drain(uint32_t voice) {}\nvoid pauseNow(uint32_t voice, bool paused) {}\n',
        }
        manifest['files'] = inventory(patched)
        kit.write_bytes(zipped({**patched, 'build-kit.json': json.dumps(manifest).encode()}))
        release.verify_kit(kit, self.root / 'manifest.json', 'file1')

    def make_plan(self, publication='publish', prerelease=True):
        tag = 'v1.0.20-rc3' if prerelease else 'v1.0.20'
        plan = release.options(tag, prerelease, publication)
        plan.update(source='a' * 40, repository='owner/repo', assets=[])
        (self.root / 'assets').mkdir()
        for name in ('player.zip', 'sources.zip'):
            path = self.root / 'assets' / name
            path.write_bytes(b'verified bytes')
            plan['assets'].append({'name': name, 'sha256': release.sha(path)})
        release.write_json(self.root / 'release-plan.json', plan)
        (self.root / 'release-notes.md').write_text('Validation limits')
        return plan

    def test_validate_only_never_creates_tag_or_release(self):
        self.make_plan(publication='validate-only')
        with patch.object(release, 'api') as api, patch.object(release, 'run') as run:
            release.publish(self.root)
        api.assert_not_called()
        run.assert_not_called()

    def publish_spies(self, plan, existing=None, corrupt_upload=False):
        calls = []
        def api(path, method='GET', data=None):
            calls.append((path, method, data))
            if '/git/ref/tags/' in path:
                return {'object': existing or {'type': 'commit', 'sha': plan['source']}}
            if '/releases/tags/' in path:
                return {'id': 1, 'html_url': 'https://example/release', 'assets':
                        [{'name': a['name'], 'digest': 'sha256:' + ('0' * 64 if corrupt_upload else a['sha256'])}
                         for a in plan['assets']]}
            return {}
        return api, calls

    def test_pushed_tag_verified_never_created_then_assets_before_publication(self):
        plan = self.make_plan()
        api, calls = self.publish_spies(plan)
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run') as run:
            release.publish(self.root)
        self.assertEqual(calls[0][:2], ('repos/owner/repo/git/ref/tags/v1.0.20-rc3', 'GET'))
        self.assertFalse(any(method == 'POST' for _, method, _ in calls))
        self.assertIn('--verify-tag', run.call_args.args)
        self.assertIn('--draft', run.call_args.args)
        self.assertEqual(calls[-1][2], {'prerelease': True, 'draft': False, 'make_latest': 'false'})

    def test_stable_publication_and_existing_annotated_tag(self):
        plan = self.make_plan(prerelease=False)
        api, calls = self.publish_spies(plan, existing={'type': 'tag', 'sha': 'c' * 40})
        def annotated(path, method='GET', data=None):
            if '/git/tags/' in path:
                calls.append((path, method, data))
                return {'object': {'type': 'commit', 'sha': plan['source']}}
            return api(path, method, data)
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=annotated), patch.object(release, 'run'):
            release.publish(self.root)
        self.assertFalse(any(method == 'POST' for _, method, _ in calls))
        self.assertEqual(calls[-1][2], {'prerelease': False, 'draft': False, 'make_latest': 'true'})

    def test_another_commits_artifact_is_refused_before_network(self):
        self.make_plan()
        with patch.dict(os.environ, {'GITHUB_SHA': 'b' * 40, 'GITHUB_REPOSITORY': 'owner/repo'}), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'another commit'):
            release.publish(self.root)
        api.assert_not_called()

    def test_asset_upload_mismatch_keeps_release_draft(self):
        plan = self.make_plan()
        api, calls = self.publish_spies(plan, corrupt_upload=True)
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run'), \
                self.assertRaisesRegex(ValueError, 'remains a draft'):
            release.publish(self.root)
        self.assertFalse(any(method == 'PATCH' for _, method, _ in calls))

    def test_existing_tag_wrong_commit_and_artifact_tampering_refused(self):
        plan = self.make_plan()
        api, _ = self.publish_spies(plan, existing={'type': 'commit', 'sha': 'b' * 40})
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run') as run:
            with self.assertRaisesRegex(ValueError, 'Existing tag'):
                release.publish(self.root)
            run.assert_not_called()
        (self.root / 'assets/player.zip').write_bytes(b'changed')
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'hash mismatch'):
            release.publish(self.root)
        api.assert_not_called()

    def tag_spies(self, existing):
        calls = []
        def api(path, method='GET', data=None):
            calls.append((path, method, data))
            if '/git/ref/tags/' in path and method == 'GET':
                if existing is None:
                    raise RuntimeError('gh failed (1): gh: Not Found (HTTP 404)')
                return {'object': existing}
            return {}
        return api, calls

    def test_manual_publish_creates_missing_tag_on_validated_commit(self):
        plan = self.make_plan()
        api, calls = self.tag_spies(None)
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api):
            release.create_tag(self.root)
        self.assertEqual(calls[-1], ('repos/owner/repo/git/refs', 'POST',
                                     {'ref': 'refs/tags/v1.0.20-rc3', 'sha': plan['source']}))

    def test_existing_tag_is_never_moved(self):
        plan = self.make_plan()
        api, calls = self.tag_spies({'type': 'commit', 'sha': 'b' * 40})
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api):
            release.create_tag(self.root)
        self.assertFalse(any(method != 'GET' for _, method, _ in calls))
        # Publication then refuses the tag that names another commit.
        api, _ = self.publish_spies(plan, existing={'type': 'commit', 'sha': 'b' * 40})
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run') as run, \
                self.assertRaisesRegex(ValueError, 'Existing tag'):
            release.publish(self.root)
        run.assert_not_called()

    def test_tag_creation_refuses_dry_runs_other_commits_and_lookup_errors(self):
        self.make_plan(publication='validate-only')
        with patch.object(release, 'api') as api:
            release.create_tag(self.root)
        api.assert_not_called()
        (self.root / 'assets').rename(self.root / 'old-assets')
        plan = self.make_plan()
        with patch.dict(os.environ, {'GITHUB_SHA': 'b' * 40, 'GITHUB_REPOSITORY': 'owner/repo'}), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'another commit'):
            release.create_tag(self.root)
        api.assert_not_called()
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=RuntimeError('gh failed (1): HTTP 403')) as api, \
                self.assertRaisesRegex(RuntimeError, '403'):
            release.create_tag(self.root)
        self.assertEqual(api.call_count, 1)

    def test_missing_tag_does_not_create_release(self):
        plan = self.make_plan()
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=RuntimeError('Not Found')), \
                patch.object(release, 'run') as run, self.assertRaises(RuntimeError):
            release.publish(self.root)
        run.assert_not_called()

    def test_prepare_and_finalize_produce_complete_artifacts_without_writes_to_github(self):
        (self.root / 'launcher').mkdir()
        (self.root / 'launcher/Updates.cs').write_text('public const string DefaultVersion = "1.0.20";')
        seed, target = 'v1.0.20-rc2-hotfix', 'v1.0.20-rc3'
        downloads = {f'RE-Outbreak-{seed}-Windows-x64.zip': player_package(seed, 'b' * 40),
                     f'RE-Outbreak-{seed}-Dependency-Sources.zip': zipped({'LICENSE': b'independent sources'})}
        metadata = {'prerelease': True, 'draft': False, 'assets':
                    [{'name': name, 'digest': 'sha256:' + hashlib.sha256(value).hexdigest()}
                     for name, value in downloads.items()]}
        work = self.root / 'work'
        def runner(*command, **kwargs):
            if command[:3] == ('git', 'rev-parse', 'HEAD'):
                return 'a' * 40
            if command[:2] == ('git', 'rev-parse'):
                return 'b' * 40
            if command[:2] == ('git', 'diff'):
                self.assertIn('--no-renames', command)
                return 'launcher/OnlineOptions.cs'
            if command[:3] == ('gh', 'release', 'download'):
                name = command[command.index('--pattern') + 1]
                (work / name).write_bytes(downloads[name])
                return ''
            raise AssertionError(command)
        environment = {'RELEASE_TAG': target, 'PRERELEASE': 'true', 'GITHUB_EVENT_NAME': 'workflow_dispatch',
                       'GITHUB_REPOSITORY': 'owner/repo', 'INPUTS_RELEASE': seed,
                       'GITHUB_SHA': 'a' * 40, 'GITHUB_REF': 'refs/heads/develop'}
        with patch.dict(os.environ, environment), patch.object(release, 'run', side_effect=runner), \
                patch.object(release, 'api', return_value=metadata) as api:
            release.prepare(self.root, work)
            self.assertEqual(api.call_args.args, (f'repos/owner/repo/releases/tags/{seed}',))
            self.assertEqual(api.call_count, 1)
        (work / 'staged').mkdir()
        (work / 'staged' / f'RE-Outbreak-{target}-Windows-x64.zip').write_bytes(player_package(target, 'a' * 40))
        release.finalize(work)
        plan = json.loads((work / 'release-plan.json').read_text())
        self.assertEqual(len(plan['assets']), 4)
        self.assertEqual(plan['source'], 'a' * 40)
        self.assertEqual(plan['publication'], 'validate-only')
        self.assertIn('not rerun', (work / 'release-notes.md').read_text())
        for asset in plan['assets']:
            self.assertEqual(release.sha(work / 'assets' / asset['name']), asset['sha256'])
        with patch.object(release, 'api') as api:
            release.publish(work)
        api.assert_not_called()

    def test_prepare_reuses_kits_from_another_repository(self):
        (self.root / 'launcher').mkdir()
        (self.root / 'launcher/Updates.cs').write_text('public const string DefaultVersion = "1.0.20";')
        seed, target = 'v1.0.20-rc2', 'v1.0.20-fork1'
        downloads = {f'RE-Outbreak-{seed}-Windows-x64.zip': player_package(seed, 'b' * 40),
                     f'RE-Outbreak-{seed}-Dependency-Sources.zip': zipped({'LICENSE': b'independent sources'})}
        metadata = {'prerelease': True, 'draft': False, 'assets':
                    [{'name': name, 'digest': 'sha256:' + hashlib.sha256(value).hexdigest()}
                     for name, value in downloads.items()]}
        work, commands = self.root / 'work', []
        def runner(*command, **kwargs):
            commands.append(command)
            if command[:3] == ('git', 'rev-parse', 'HEAD'):
                return 'a' * 40
            if command[:2] == ('git', 'rev-parse'):
                self.assertEqual(command[2], f'refs/release-inputs/{seed}^{{commit}}')
                return 'b' * 40
            if command[:2] in (('git', 'fetch'), ('git', 'diff')):
                return ''
            if command[:3] == ('gh', 'release', 'download'):
                self.assertEqual(command[command.index('--repo') + 1], 'Upstream/reo')
                name = command[command.index('--pattern') + 1]
                (work / name).write_bytes(downloads[name])
                return ''
            raise AssertionError(command)
        environment = {'RELEASE_TAG': target, 'PRERELEASE': 'true', 'GITHUB_EVENT_NAME': 'workflow_dispatch',
                       'GITHUB_REPOSITORY': 'fork/reo', 'INPUTS_REPOSITORY': 'Upstream/reo',
                       'INPUTS_RELEASE': seed, 'GITHUB_SHA': 'a' * 40, 'GITHUB_REF': 'refs/heads/main',
                       'PUBLISH': 'true'}
        with patch.dict(os.environ, environment), patch.object(release, 'run', side_effect=runner), \
                patch.object(release, 'api', return_value=metadata) as api:
            release.prepare(self.root, work)
        self.assertEqual(api.call_args.args, (f'repos/Upstream/reo/releases/tags/{seed}',))
        fetch = next(c for c in commands if c[:2] == ('git', 'fetch'))
        self.assertIn('https://github.com/Upstream/reo.git', fetch)
        self.assertIn(f'refs/tags/{seed}:refs/release-inputs/{seed}', fetch)
        opts = json.loads((work / 'options.json').read_text())
        self.assertEqual((opts['repository'], opts['inputsRepository'], opts['publication']),
                         ('fork/reo', 'Upstream/reo', 'publish'))

    def test_stable_preparation_from_develop_refused_before_network(self):
        environment = {'RELEASE_TAG': 'v1.0.20', 'PRERELEASE': 'false', 'GITHUB_EVENT_NAME': 'workflow_dispatch',
                       'GITHUB_REPOSITORY': 'owner/repo',
                       'INPUTS_RELEASE': 'v1.0.20-rc2-hotfix', 'GITHUB_SHA': 'a' * 40,
                       'GITHUB_REF': 'refs/heads/develop'}
        with patch.dict(os.environ, environment), patch.object(release, 'run', return_value='a' * 40), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'Select main'):
            release.prepare(self.root, self.root / 'work')
        api.assert_not_called()

    def test_stable_tag_off_main_refused_before_network(self):
        environment = {'GITHUB_EVENT_NAME': 'workflow_dispatch', 'GITHUB_REF': 'refs/heads/develop',
                       'RELEASE_TAG': 'v1.0.20', 'PRERELEASE': 'false', 'PUBLISH': 'true',
                       'GITHUB_REPOSITORY': 'owner/repo', 'INPUTS_RELEASE': 'v1.0.20-rc2-hotfix',
                       'GITHUB_SHA': 'a' * 40}
        def runner(*command, **kwargs):
            if command[:3] == ('git', 'merge-base', '--is-ancestor'):
                raise RuntimeError('git failed (1): ')
            return 'a' * 40
        with patch.dict(os.environ, environment), patch.object(release, 'run', side_effect=runner), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'on main'):
            release.prepare(self.root, self.root / 'work')
        api.assert_not_called()


class MissingInputReleaseTests(unittest.TestCase):
    def test_missing_input_tag_names_the_repository_and_release(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'launcher').mkdir()
            (root / 'launcher/Updates.cs').write_text('public const string DefaultVersion = "2.0.0";')
            def runner(*command, **kwargs):
                if command[:3] == ('git', 'rev-parse', 'HEAD'):
                    return 'a' * 40
                raise RuntimeError("git failed (128): fatal: ambiguous argument 'refs/tags/v1.0.20^{commit}'")
            environment = {'GITHUB_EVENT_NAME': 'workflow_dispatch', 'RELEASE_TAG': 'v2.0.0-rc1',
                           'PRERELEASE': 'true', 'PUBLISH': 'false', 'GITHUB_SHA': 'a' * 40,
                           'GITHUB_REF': 'refs/heads/main', 'GITHUB_REPOSITORY': 'fork/reo',
                           'INPUTS_RELEASE': 'v1.0.20'}
            for inputs in ('fork/reo', 'Upstream/reo'):
                with self.subTest(inputs=inputs), patch.dict(os.environ, {**environment, 'INPUTS_REPOSITORY': inputs}), \
                        patch.object(release, 'run', side_effect=runner), patch.object(release, 'api') as api, \
                        self.assertRaisesRegex(ValueError, inputs + ' has no tag v1.0.20'):
                    release.prepare(root, root / 'work')
                api.assert_not_called()

class PatchNotesTests(unittest.TestCase):
    def test_release_notes_come_from_the_matching_patch_notes_section(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.assertIsNone(release.patch_notes(root, 'v2.0.0-rc1'))
            (root / 'PATCH_NOTES.md').write_text(
                '# Notes\n\nIntro.\n\n## v2.0.0-rc10\n\n- Wrong one\n\n'
                '## v2.0.0-rc1 (testing prerelease)\n\n### Fixes\n\n- Right one\n\n## v1.0.20\n\n- Old\n')
            self.assertEqual(release.patch_notes(root, 'v2.0.0-rc1'),
                             '## v2.0.0-rc1 (testing prerelease)\n\n### Fixes\n\n- Right one')
            self.assertIsNone(release.patch_notes(root, 'v3.0.0'))

    def test_shipped_patch_notes_cover_the_launcher_version(self):
        root = Path(__file__).resolve().parents[2]
        version = re.search(r'DefaultVersion\s*=\s*"([^"]+)"', (root / 'launcher/Updates.cs').read_text(encoding='utf-8-sig'))[1]
        notes = release.patch_notes(root, 'v' + version + '-rc1') or release.patch_notes(root, 'v' + version)
        self.assertIsNotNone(notes, 'PATCH_NOTES.md needs a section for the launcher version ' + version)

@unittest.skipIf(os.name == 'nt', 'Platform packages carry Unix permissions')
class PlatformPackageTests(unittest.TestCase):
    TAG = 'v2.0.0-rc1'

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.addCleanup(self.directory.cleanup)
        self.source = self.root / 'source'
        self.files = {'CMakeLists.txt': 'project(reo)\n',
                      'launcher/Updates.cs': 'public const string DefaultVersion = "2.0.0";\n',
                      'tools/linux/build.py': 'print("build")\n', 'tools/macos/build.py': 'print("build")\n',
                      'StartLauncher.sh': '#!/bin/sh\n', 'StartOutbreakMac.command': '#!/bin/zsh\n',
                      'LICENSE': 'license\n', 'NOTICE.md': 'notice\n', 'PATCH_NOTES.md': '# Notes\n',
                      'LICENSES/MIT.txt': 'mit\n', 'docs/GUIDE.md': 'guide\n', 'runtime/a.cpp': 'int a;\n'}
        self.commit()
        self.launcher = self.root / 'launcher-out'
        (self.launcher / 'Assets').mkdir(parents=True)
        (self.launcher / 'Assets/font.ttf').write_bytes(b'font')
        for name in ('Outbreak.Launcher', 'libReo.Platform.so', 'libReo.Platform.dylib'):
            (self.launcher / name).write_bytes(b'binary')
        (self.launcher / 'Outbreak.Launcher').chmod(0o755)

    def git(self, *args):
        return subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', *args],
                              cwd=self.source, check=True, capture_output=True, text=True).stdout.strip()

    def commit(self, extra=None):
        for name, text in {**self.files, **(extra or {})}.items():
            path = self.source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        if not (self.source / '.git').exists():
            self.git('init', '-q')
        self.git('add', '-A')
        for name in ('StartLauncher.sh', 'StartOutbreakMac.command'):
            self.git('update-index', '--chmod=+x', name)
        self.git('commit', '-q', '-m', 'fixture')
        self.sha = self.git('rev-parse', 'HEAD')

    def env(self, **extra):
        return patch.dict(os.environ, {'GITHUB_EVENT_NAME': 'workflow_dispatch', 'RELEASE_TAG': self.TAG,
                                       'PRERELEASE': 'true', 'PUBLISH': 'true', 'GITHUB_SHA': self.sha,
                                       'GITHUB_REPOSITORY': 'owner/repo', 'GITHUB_REF': 'refs/heads/dev',
                                       **extra})

    def package(self, platform='linux-x64', work='work'):
        with self.env():
            release.package_platform(self.source, self.root / work, platform, self.launcher)
        return self.root / work / release.platform_package_name(self.TAG, platform)

    def test_linux_package_holds_the_launcher_build_and_one_game_source_archive(self):
        package = self.package()
        self.assertEqual(package.name, 'RE-Outbreak-v2.0.0-rc1-Linux-x64.zip')
        self.assertEqual((package.parent / (package.name + '.sha256')).read_text(),
                         release.sha(package) + '  ' + package.name + '\n')
        self.assertFalse((package.parent / 'game-source.zip').exists())
        prefix = 'RE-Outbreak-v2.0.0-rc1-Linux-x64/'
        with zipfile.ZipFile(package) as archive:
            names = {n[len(prefix):] for n in archive.namelist()}
            self.assertEqual(names, {'Outbreak.Launcher', 'linux-x64/Outbreak.Launcher', 'linux-x64/Assets/font.ttf',
                                     'linux-x64/libReo.Platform.so', 'linux-x64/libReo.Platform.dylib',
                                     'game-source.zip', 'release.json', 'LICENSE', 'NOTICE.md',
                                     'PATCH_NOTES.md', 'LICENSES/MIT.txt'})
            mode = lambda name: archive.getinfo(prefix + name).external_attr >> 16
            self.assertEqual(mode('linux-x64/Outbreak.Launcher') & 0o777, 0o755)
            self.assertEqual(mode('Outbreak.Launcher') & 0o170000, stat.S_IFLNK)
            self.assertEqual(archive.read(prefix + 'Outbreak.Launcher'), b'linux-x64/Outbreak.Launcher')
            identity = json.loads(archive.read(prefix + 'release.json'))
            game = archive.read(prefix + 'game-source.zip')
        self.assertEqual((identity['releaseTag'], identity['version'], identity['revision'], identity['layout']),
                         (self.TAG, '2.0.0', self.sha, 'launcher-and-game-source'))
        self.assertEqual(identity['gameSourceSha256'], hashlib.sha256(game).hexdigest())
        with zipfile.ZipFile(io.BytesIO(game)) as inner:
            files = {n for n in inner.namelist() if not n.endswith('/')}
        self.assertIn('tools/linux/build.py', files)
        self.assertIn('runtime/a.cpp', files)
        self.assertFalse(any(n.startswith(('docs/', 'launcher/')) for n in files))

        extract = self.root / 'extracted'
        subprocess.run(['unzip', '-q', str(package), '-d', str(extract)], check=True)
        link = extract / prefix / 'Outbreak.Launcher'
        self.assertTrue(link.is_symlink())
        self.assertEqual(link.resolve(), (extract / prefix / 'linux-x64/Outbreak.Launcher').resolve())

    def test_package_refuses_incomplete_launcher_private_files_and_wrong_version(self):
        (self.launcher / 'libReo.Platform.so').unlink()
        with self.assertRaisesRegex(ValueError, 'missing libReo.Platform.so'):
            self.package()
        with self.env(GITHUB_SHA='f' * 40), self.assertRaisesRegex(ValueError, 'dispatched commit'):
            release.package_platform(self.source, self.root / 'w', 'osx-arm64', self.launcher)
        with self.env(RELEASE_TAG='v2.0.1-rc1'), self.assertRaisesRegex(ValueError, 'DefaultVersion'):
            release.package_platform(self.source, self.root / 'w', 'osx-arm64', self.launcher)
        self.commit({'recomp/disc.iso': 'private'})
        with self.assertRaisesRegex(ValueError, 'Private game content'):
            self.package('osx-arm64')

    def make_plan(self, work):
        (work / 'assets').mkdir(parents=True)
        (work / 'assets/player.zip').write_bytes(b'windows')
        plan = release.options(self.TAG, True, 'publish')
        plan.update(source=self.sha, repository='owner/repo',
                    assets=[{'name': 'player.zip', 'sha256': release.sha(work / 'assets/player.zip')}])
        release.write_json(work / 'release-plan.json', plan)
        (work / 'release-notes.md').write_text('Notes\n')

    def test_attach_adds_verified_packages_to_the_release_plan(self):
        extra = self.root / 'extra'
        extra.mkdir()
        for platform in release.PLATFORMS:
            package = self.package(platform, 'work-' + platform)
            for path in (package, package.parent / (package.name + '.sha256')):
                path.rename(extra / path.name)
        work = self.root / 'release'
        self.make_plan(work)
        with self.env():
            release.attach(work, extra, ['linux-x64', 'osx-arm64'])
            plan = release.verified_plan(work)
        self.assertEqual([a['name'] for a in plan['assets']],
                         ['RE-Outbreak-v2.0.0-rc1-Linux-x64.zip', 'RE-Outbreak-v2.0.0-rc1-Linux-x64.zip.sha256',
                          'RE-Outbreak-v2.0.0-rc1-macOS-arm64.zip', 'RE-Outbreak-v2.0.0-rc1-macOS-arm64.zip.sha256',
                          'player.zip'])
        self.assertIn('Linux x64 and macOS', (work / 'release-notes.md').read_text())

    def test_attach_refuses_missing_extra_tampered_and_foreign_packages(self):
        package = self.package()
        checksum = package.parent / (package.name + '.sha256')
        work = self.root / 'release'
        self.make_plan(work)
        with self.env(), self.assertRaisesRegex(ValueError, 'Missing platform package'):
            release.attach(work, package.parent, ['linux-x64', 'osx-arm64'])
        with self.env(), self.assertRaisesRegex(ValueError, 'Unexpected platform release files'):
            release.attach(work, package.parent, [])
        (package.parent / 'leftover.txt').write_text('x')
        with self.env(), self.assertRaisesRegex(ValueError, 'Unexpected platform release files'):
            release.attach(work, package.parent, ['linux-x64'])
        (package.parent / 'leftover.txt').unlink()
        with zipfile.ZipFile(package, 'a') as archive:
            archive.writestr('RE-Outbreak-v2.0.0-rc1-Linux-x64/extra.txt', 'tampered')
        with self.env(), self.assertRaisesRegex(ValueError, 'checksum mismatch'):
            release.attach(work, package.parent, ['linux-x64'])
        checksum.write_text(release.sha(package) + '  ' + package.name + '\n')
        with self.env(), self.assertRaisesRegex(ValueError, 'more than the launcher build'):
            release.attach(work, package.parent, ['linux-x64'])
        package.unlink()
        checksum.unlink()
        package = self.package(work='work-again')
        package.rename(checksum.parent / package.name)
        (package.parent / (package.name + '.sha256')).rename(checksum)
        package = checksum.parent / package.name
        plan = json.loads((work / 'release-plan.json').read_text())
        plan['source'] = 'e' * 40
        release.write_json(work / 'release-plan.json', plan)
        with self.env(GITHUB_SHA='e' * 40), self.assertRaisesRegex(ValueError, 'identity mismatch'):
            release.attach(work, package.parent, ['linux-x64'])
        self.assertEqual(sorted(p.name for p in (work / 'assets').iterdir()), ['player.zip'])


if __name__ == '__main__':
    unittest.main()

import calendar
import hashlib
import io
import stat
import json
import os
from pathlib import Path
import re
import shutil
import struct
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


# The variables release.py reads. CI runs these tests inside release jobs, whose own values
# (PUBLISH=true in a publish run) must not reach a test that does not set them itself.
RELEASE_ENVIRONMENT = ('PUBLISH', 'RELEASE_TAG', 'PRERELEASE', 'GITHUB_EVENT_NAME',
                       'GITHUB_SHA', 'GITHUB_REF', 'GITHUB_REPOSITORY', 'GH_TOKEN', 'GITHUB_TOKEN',
                       'RELEASE_TOKEN')


def clean_environment(test):
    """Remove the release variables for one test; patch.dict restores them afterwards."""
    patcher = patch.dict(os.environ)
    patcher.start()
    test.addCleanup(patcher.stop)
    for key in RELEASE_ENVIRONMENT:
        os.environ.pop(key, None)


def inventory(files):
    return [{'path': name, 'sha256': hashlib.sha256(value).hexdigest(), 'bytes': len(value)}
            for name, value in files.items()]


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        clean_environment(self)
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

    def publish_spies(self, plan, existing=None, corrupt_upload=False, releases=None):
        """Fake GitHub API. `releases` lists the releases already there; the draft that
        `gh release create` makes appears in the list once it has been called."""
        calls = []
        state = {'releases': list(releases or [])}
        def api(path, method='GET', data=None):
            calls.append((path, method, data))
            if '/git/ref/tags/' in path:
                return {'object': existing or {'type': 'commit', 'sha': plan['source']}}
            if '/releases/tags/' in path:
                raise RuntimeError('gh failed (1): gh: Not Found (HTTP 404)')  # drafts are not served here
            if '/releases?' in path:
                return state['releases'] if 'page=1' in path else []
            if re.search(r'/releases/\d+$', path) and method == 'GET':
                return {'id': int(path.rsplit('/', 1)[1]), 'html_url': 'https://example/release', 'assets':
                        [{'name': a['name'], 'digest': 'sha256:' + ('0' * 64 if corrupt_upload else a['sha256'])}
                         for a in plan['assets']]}
            return {}
        def run(*args, **kwargs):
            calls.append((args, 'RUN', None))
            if args[:3] == ('gh', 'release', 'create'):
                state['releases'].append({'id': 7, 'tag_name': args[3], 'draft': True})
            return ''
        api.run = run
        return api, calls

    def test_pushed_tag_verified_never_created_then_assets_before_publication(self):
        plan = self.make_plan()
        api, calls = self.publish_spies(plan)
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run', side_effect=api.run):
            release.publish(self.root)
        self.assertEqual(calls[0][:2], ('repos/owner/repo/git/ref/tags/v1.0.20-rc3', 'GET'))
        self.assertFalse(any(method == 'POST' for _, method, _ in calls))
        create = next(args for args, method, _ in calls if method == 'RUN')
        self.assertEqual(create[:3], ('gh', 'release', 'create'))
        self.assertIn('--verify-tag', create)
        self.assertIn('--draft', create)
        # The new draft is found in the release list (drafts are never served by tag).
        self.assertFalse(any('/releases/tags/' in str(path) for path, _, _ in calls))
        self.assertEqual(calls[-1][:2], ('repos/owner/repo/releases/7', 'PATCH'))
        self.assertEqual({k: calls[-1][2][k] for k in ('prerelease', 'draft', 'make_latest')},
                         {'prerelease': True, 'draft': False, 'make_latest': 'false'})
        self.assertEqual(calls[-1][2]['body'], (self.root / 'release-notes.md').read_text(encoding='utf-8'))

    def test_a_draft_left_by_an_earlier_run_is_reused(self):
        plan = self.make_plan()
        api, calls = self.publish_spies(plan, releases=[{'id': 3, 'tag_name': 'v1.0.20-rc3', 'draft': True},
                                                        {'id': 4, 'tag_name': 'v1.0.19', 'draft': False}])
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run', side_effect=api.run):
            release.publish(self.root)
        runs = [args for args, method, _ in calls if method == 'RUN']
        self.assertEqual(len(runs), 1)
        self.assertEqual(runs[0][:4], ('gh', 'release', 'upload', 'v1.0.20-rc3'))
        self.assertIn('--clobber', runs[0])
        self.assertEqual(calls[-1][:2], ('repos/owner/repo/releases/3', 'PATCH'))
        self.assertFalse(calls[-1][2]['draft'])

    def test_a_published_release_or_several_drafts_are_refused(self):
        plan = self.make_plan()
        for releases, message in (([{'id': 3, 'tag_name': 'v1.0.20-rc3', 'draft': False}], 'already published'),
                                  ([{'id': 3, 'tag_name': 'v1.0.20-rc3', 'draft': True},
                                    {'id': 5, 'tag_name': 'v1.0.20-rc3', 'draft': True}], '2 draft releases')):
            api, calls = self.publish_spies(plan, releases=releases)
            with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                    patch.object(release, 'api', side_effect=api), patch.object(release, 'run', side_effect=api.run), \
                    self.assertRaisesRegex(ValueError, message):
                release.publish(self.root)
            self.assertFalse(any(method in ('RUN', 'PATCH') for _, method, _ in calls))

    def test_stable_publication_and_existing_annotated_tag(self):
        plan = self.make_plan(prerelease=False)
        api, calls = self.publish_spies(plan, existing={'type': 'tag', 'sha': 'c' * 40})
        def annotated(path, method='GET', data=None):
            if '/git/tags/' in path:
                calls.append((path, method, data))
                return {'object': {'type': 'commit', 'sha': plan['source']}}
            return api(path, method, data)
        with patch.dict(os.environ, {'GITHUB_SHA': plan['source'], 'GITHUB_REPOSITORY': plan['repository']}), \
                patch.object(release, 'api', side_effect=annotated), patch.object(release, 'run', side_effect=api.run):
            release.publish(self.root)
        self.assertFalse(any(method == 'POST' for _, method, _ in calls))
        self.assertEqual({k: calls[-1][2][k] for k in ('prerelease', 'draft', 'make_latest')},
                         {'prerelease': False, 'draft': False, 'make_latest': 'true'})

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
                patch.object(release, 'api', side_effect=api), patch.object(release, 'run', side_effect=api.run), \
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

    def test_prepare_checks_the_notes_before_anything_is_built(self):
        (self.root / 'launcher').mkdir()
        (self.root / 'launcher/Updates.cs').write_text('public const string DefaultVersion = "2.0.0";')
        environment = {'RELEASE_TAG': 'v2.0.0-rc1', 'PRERELEASE': 'true', 'GITHUB_EVENT_NAME': 'workflow_dispatch',
                       'GITHUB_REPOSITORY': 'owner/repo', 'GITHUB_SHA': 'a' * 40,
                       'GITHUB_REF': 'refs/heads/develop'}
        last = [{'tag_name': 'v2.0.0-rc2', 'draft': True, 'body': '- Draft'},
                {'tag_name': 'v2.0.0-rc0', 'draft': False, 'body': '- Notes\r\n\r\nBuilt from `b`. Each package'}]
        # The notes are the whole of PATCH_NOTES.md: missing, or with version headings, nothing is built.
        for text, message in ((None, 'PATCH_NOTES.md is empty'),
                              ('## v2.0.0-rc1 (testing prerelease)\n\n- Notes\n', 'without version headings')):
            if text is not None:
                (self.root / 'PATCH_NOTES.md').write_text(text)
            with self.subTest(message=message), patch.dict(os.environ, environment), \
                    patch.object(release, 'run', return_value='a' * 40), patch.object(release, 'api') as api, \
                    self.assertRaisesRegex(ValueError, message):
                release.prepare(self.root, self.root / 'work')
            api.assert_not_called()
            self.assertFalse((self.root / 'work').exists())
        # Notes left from the last published release stop a publish run before anything is built.
        (self.root / 'PATCH_NOTES.md').write_text('- Notes\n')
        with patch.dict(os.environ, environment | {'PUBLISH': 'true'}), \
                patch.object(release, 'run', return_value='a' * 40), \
                patch.object(release, 'api', return_value=last) as api, \
                self.assertRaisesRegex(ValueError, 'still holds the notes published with v2.0.0-rc0'):
            release.prepare(self.root, self.root / 'work')
        api.assert_called_once_with('repos/owner/repo/releases?per_page=20')
        self.assertFalse((self.root / 'work').exists())
        # A publish run that cannot read the last release stops too.
        with patch.dict(os.environ, environment | {'PUBLISH': 'true'}), \
                patch.object(release, 'run', return_value='a' * 40), \
                patch.object(release, 'api', side_effect=RuntimeError('gh failed (4)')), \
                self.assertRaisesRegex(ValueError, 'Could not compare'):
            release.prepare(self.root, self.root / 'work')
        # A validate-only run warns and goes on.
        with patch.dict(os.environ, environment), patch.object(release, 'run', return_value='a' * 40), \
                patch.object(release, 'api', return_value=last), \
                patch('builtins.print') as printed:
            release.prepare(self.root, self.root / 'work')
        self.assertTrue(any('::warning::' in str(call) for call in printed.call_args_list))
        shutil.rmtree(self.root / 'work')
        (self.root / 'PATCH_NOTES.md').write_text('- New notes\n')
        with patch.dict(os.environ, environment), patch.object(release, 'run', return_value='a' * 40), \
                patch.object(release, 'api', return_value=last):
            release.prepare(self.root, self.root / 'work')
        opts = json.loads((self.root / 'work/options.json').read_text())
        self.assertEqual((opts['source'], opts['repository'], opts['publication']),
                         ('a' * 40, 'owner/repo', 'validate-only'))

    def test_stable_preparation_from_develop_refused_before_network(self):
        environment = {'RELEASE_TAG': 'v1.0.20', 'PRERELEASE': 'false', 'GITHUB_EVENT_NAME': 'workflow_dispatch',
                       'GITHUB_REPOSITORY': 'owner/repo',
                       'GITHUB_SHA': 'a' * 40, 'GITHUB_REF': 'refs/heads/develop'}
        with patch.dict(os.environ, environment), patch.object(release, 'run', return_value='a' * 40), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'Select main'):
            release.prepare(self.root, self.root / 'work')
        api.assert_not_called()

    def test_stable_tag_off_main_refused_before_network(self):
        environment = {'GITHUB_EVENT_NAME': 'workflow_dispatch', 'GITHUB_REF': 'refs/heads/develop',
                       'RELEASE_TAG': 'v1.0.20', 'PRERELEASE': 'false', 'PUBLISH': 'true',
                       'GITHUB_REPOSITORY': 'owner/repo', 'GITHUB_SHA': 'a' * 40}
        def runner(*command, **kwargs):
            if command[:3] == ('git', 'merge-base', '--is-ancestor'):
                raise RuntimeError('git failed (1): ')
            return 'a' * 40
        with patch.dict(os.environ, environment), patch.object(release, 'run', side_effect=runner), \
                patch.object(release, 'api') as api, self.assertRaisesRegex(ValueError, 'on main'):
            release.prepare(self.root, self.root / 'work')
        api.assert_not_called()


class PatchNotesTests(unittest.TestCase):
    def setUp(self):
        clean_environment(self)

    def test_release_notes_are_the_whole_patch_notes_file(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.assertIsNone(release.patch_notes(root))
            (root / 'PATCH_NOTES.md').write_text(' \n\n')
            self.assertIsNone(release.patch_notes(root))
            (root / 'PATCH_NOTES.md').write_bytes(b'Intro.\r\n\r\n## Fixes\r\n\r\n- One v2.0.0 fix\r\n')
            self.assertEqual(release.release_notes(root), 'Intro.\n\n## Fixes\n\n- One v2.0.0 fix')
            for heading in ('## v2.0.0-rc1 (testing prerelease)', '# 1.0.20', '### v3.1.4'):
                with self.subTest(heading=heading):
                    (root / 'PATCH_NOTES.md').write_text('- Notes\n\n' + heading + '\n\n- Old\n')
                    with self.assertRaisesRegex(ValueError, 'without version headings'):
                        release.release_notes(root)

    def test_repeated_notes_are_found_in_the_newest_published_release(self):
        body = '- Notes' + release.BUILT_FROM + 'abc`. Each package holds the launcher.'
        cases = (([{'tag_name': 'v2.0.0-rc1', 'draft': False, 'body': body}], 'v2.0.0-rc1'),
                 ([{'tag_name': 'v2.0.0-rc1', 'draft': False, 'body': body.replace('\n', '\r\n')}], 'v2.0.0-rc1'),
                 ([{'tag_name': 'v2.0.0-rc2', 'draft': True, 'body': '- Other'},
                   {'tag_name': 'v2.0.0-rc1', 'draft': False, 'body': body}], 'v2.0.0-rc1'),
                 # The release being prepared (a rerun after its draft or tag exists) is not "the last one".
                 ([{'tag_name': 'v2.0.0-rc3', 'draft': False, 'body': body}], None),
                 ([{'tag_name': 'v2.0.0-rc1', 'draft': False, 'body': '- Other' + release.BUILT_FROM + 'abc`.'},
                   {'tag_name': 'v2.0.0-rc0', 'draft': False, 'body': body}], None),
                 ([], None))
        for releases, expected in cases:
            with self.subTest(expected=expected, releases=len(releases)), \
                    patch.object(release, 'api', return_value=releases):
                self.assertEqual(release.published_with('- Notes', 'owner/repo', 'v2.0.0-rc3'), expected)

    def test_every_launcher_package_has_a_license_notice(self):
        # The launcher is published self-contained: every NuGet package in its lock file ships
        # inside it, so NOTICE.md must name it and the license files it links must exist.
        root = Path(__file__).resolve().parents[2]
        notice = (root / 'NOTICE.md').read_text(encoding='utf-8')
        lock = json.loads((root / 'launcher/desktop/packages.lock.json').read_text(encoding='utf-8'))
        packages = {name for target in lock['dependencies'].values()
                    for name, entry in target.items() if entry.get('type') != 'Project'}
        self.assertTrue(packages)
        for name in sorted(packages):
            with self.subTest(package=name):
                self.assertIn(name.split('.')[0], notice, 'NOTICE.md needs a row for ' + name)
        for link in re.findall(r'\]\((LICENSES/[^)]+)\)', notice):
            with self.subTest(license=link):
                self.assertTrue((root / link).is_file(), link)

    def test_shipped_patch_notes_are_release_notes(self):
        # PATCH_NOTES.md holds the next release's notes only: some text, no version headings.
        root = Path(__file__).resolve().parents[2]
        self.assertTrue(release.release_notes(root))

@unittest.skipIf(os.name == 'nt', 'Platform packages carry Unix permissions')
class PlatformPackageTests(unittest.TestCase):
    TAG = 'v2.0.0-rc1'

    def setUp(self):
        clean_environment(self)
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.addCleanup(self.directory.cleanup)
        self.source = self.root / 'source'
        self.files = {'CMakeLists.txt': 'project(reo)\n',
                      'launcher/Updates.cs': 'public const string DefaultVersion = "2.0.0";\n',
                      'tools/linux/build.py': 'print("build")\n', 'tools/macos/build.py': 'print("build")\n',
                      'StartLauncher.sh': '#!/bin/sh\n', 'StartOutbreakMac.command': '#!/bin/zsh\n',
                      'LICENSE': 'license\n', 'NOTICE.md': 'notice\n',
                      'PATCH_NOTES.md': 'Intro.\n\n## Fixes\n\n- Fixture notes\n',
                      'LICENSES/MIT.txt': 'mit\n', 'docs/GUIDE.md': 'guide\n', 'runtime/a.cpp': 'int a;\n',
                      'tools/windows/build.py': 'print("build")\n', 'launcher/native.manifest': '<assembly/>\n',
                      'launcher/Assets/game-icon.rc': '1 ICON "app-icon.ico"\n', 'launcher/Assets/app-icon.ico': 'ico',
                      'launcher/Main.cs': 'class Main {}\n', 'launcher/Assets/app-icon.png': 'png',
                      'README.md': 'See [setup](network/server/SETUP.md) and [builds](docs/LOCAL_BUILDS.md).\n',
                      'REQUIREMENTS.md': 'Vulkan 1.3\n',
                      'recomplauncher.json': (Path(__file__).resolve().parents[2] / 'recomplauncher.json').read_text()}
        self.commit()
        self.launchers = {}
        for platform, spec in release.PLATFORMS.items():
            launcher = self.launchers[platform] = self.root / ('launcher-' + platform)
            (launcher / 'Assets').mkdir(parents=True)
            (launcher / 'Assets/font.ttf').write_bytes(b'font')
            for name in (spec['launcher'], spec['bridge'], *spec['helpers'], 'LICENSE'):
                (launcher / name).write_bytes(b'binary')
            (launcher / spec['launcher']).chmod(0o755)
        # publish-windows.ps1 copies the runtime licences, which the repository may also ship.
        (self.launchers['win-x64'] / 'LICENSES').mkdir()
        (self.launchers['win-x64'] / 'LICENSES/MIT.txt').write_text('runtime copy\n')
        (self.launchers['win-x64'] / 'LICENSES/Runtime-NOTICES.TXT').write_text('runtime\n')
        self.launcher = self.launchers['linux-x64']
        self.server = self.root / 'server'
        (self.server / 'source').mkdir(parents=True)
        server_files = {'source/run.py': b'print("server")\n', 'requirements.txt': b'aiohttp\n',
                        'README.md': b'server\n'}
        for name, data in server_files.items():
            (self.server / name).write_bytes(data)
        release.write_json(self.server / 'server-manifest.json', {
            'format': 2, 'runtime': 'external-python', 'architecture': 'win-x64',
            'files': [{'path': n, 'sha256': hashlib.sha256(d).hexdigest()} for n, d in server_files.items()]})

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
            release.package_platform(self.source, self.root / work, platform, self.launchers[platform],
                                     self.server if platform == 'win-x64' else None)
        return self.root / work / release.platform_package_name(self.TAG, platform)

    def test_every_platform_package_takes_this_releases_patch_notes(self):
        # Windows and Linux packages ship PATCH_NOTES.md (their launchers embed it): this release's
        # notes, so a package refuses an empty file or one that still carries version headings.
        for text, message in (('## v2.0.0-rc0 (testing prerelease)\n\n- Old\n', 'without version headings'),
                              ('\n', 'PATCH_NOTES.md is empty')):
            self.commit({'PATCH_NOTES.md': text})
            for platform in ('win-x64', 'linux-x64'):
                with self.subTest(platform=platform, message=message), self.assertRaisesRegex(ValueError, message):
                    self.package(platform, 'work-' + platform)
                self.assertFalse((self.root / ('work-' + platform)).exists())
        self.commit({'PATCH_NOTES.md': 'Intro.\n\n## Fixes\n\n- This release\n'})
        for platform in ('win-x64', 'linux-x64'):
            with self.subTest(platform=platform), zipfile.ZipFile(self.package(platform, 'ok-' + platform)) as archive:
                notes = next(n for n in archive.namelist() if n.endswith('/PATCH_NOTES.md'))
                self.assertEqual(archive.read(notes), b'Intro.\n\n## Fixes\n\n- This release\n')

    def test_linux_package_holds_the_launcher_build_and_one_game_source_archive(self):
        package = self.package()
        self.assertEqual(package.name, 'RE-Outbreak-Enhanced-Linux-x64-v2.0.0-rc1.zip')
        self.assertEqual((package.parent / (package.name + '.sha256')).read_text(),
                         release.sha(package) + '  ' + package.name + '\n')
        self.assertFalse((package.parent / 'game-source.zip').exists())
        prefix = 'RE-Outbreak-Enhanced-Linux-x64-v2.0.0-rc1/'
        with zipfile.ZipFile(package) as archive:
            names = {n[len(prefix):] for n in archive.namelist()}
            self.assertEqual(names, {'Outbreak.Launcher', 'Assets/font.ttf', 'libReo.Platform.so',
                                     'game-source.zip', 'release.json', 'LICENSE',
                                     'NOTICE.md', 'PATCH_NOTES.md', 'LICENSES/MIT.txt',
                                     'recomplauncher.json', 'package-manifest.json'})
            # RecompLauncher can install the zip too: its manifest starts this launcher.
            starter = json.loads(archive.read(prefix + 'recomplauncher.json'))
            self.assertIn('Outbreak.Launcher', starter['start']['program'])
            # The launcher updates in place from the inventory (launcher/Updates.Package.cs).
            listing = json.loads(archive.read(prefix + 'package-manifest.json'))
            self.assertEqual({i['path'] for i in listing} | {'package-manifest.json'}, names)
            for item in listing:
                self.assertEqual(hashlib.sha256(archive.read(prefix + item['path'])).hexdigest(), item['sha256'])
            mode = lambda name: archive.getinfo(prefix + name).external_attr >> 16
            self.assertEqual(mode('Outbreak.Launcher') & 0o777, 0o755)
            self.assertEqual(archive.read(prefix + 'LICENSE'), b'license\n')
            identity = json.loads(archive.read(prefix + 'release.json'))
            game = archive.read(prefix + 'game-source.zip')
        self.assertEqual((identity['releaseTag'], identity['version'], identity['revision'], identity['layout']),
                         (self.TAG, '2.0.0', self.sha, 'launcher-and-game-source'))
        self.assertEqual((identity['updateFormat'], identity['source']), (2, 'https://github.com/slurrps-mcgee/reo'))
        self.assertEqual(identity['gameSourceSha256'], hashlib.sha256(game).hexdigest())
        with zipfile.ZipFile(io.BytesIO(game)) as inner:
            files = {n for n in inner.namelist() if not n.endswith('/')}
            inner_times = {i.date_time for i in inner.infolist()}
            inner_mode = inner.getinfo('tools/linux/build.py').external_attr >> 16
        self.assertIn('tools/linux/build.py', files)
        self.assertIn('runtime/a.cpp', files)
        self.assertEqual(inner_mode & 0o777, 0o644)  # git's file modes are kept
        # ZIP times have no time zone: both archives carry a time a day before the commit, so
        # no unzip tool anywhere sees a file from the future (ninja would never finish).
        committed = int(subprocess.run(['git', 'show', '-s', '--format=%ct', self.sha], cwd=self.source,
                                       capture_output=True, text=True, check=True).stdout)
        expected = release._zip_time(committed)
        self.assertLessEqual(committed - 86400 - calendar.timegm(expected), 1)
        with zipfile.ZipFile(package) as archive:
            self.assertEqual({i.date_time for i in archive.infolist()}, {expected})
        self.assertEqual(inner_times, {expected})
        self.assertFalse(any(n.startswith('docs/') for n in files))
        self.assertEqual({n for n in files if n.startswith('launcher/')}, set(release.GAME_SOURCE_LAUNCHER_FILES))

    def test_windows_package_is_a_v1_updater_compatible_source_build(self):
        package = self.package('win-x64')
        self.assertEqual(package.name, 'RE-Outbreak-Enhanced-Windows-x64-v2.0.0-rc1.zip')
        # v1.x launchers pick a release's only RE-Outbreak-*Windows-x64*.zip (Updates.ParseRelease).
        self.assertTrue(package.name.startswith('RE-Outbreak-') and 'Windows-x64' in package.name)
        prefix = package.name[:-len('.zip')] + '/'
        with zipfile.ZipFile(package) as archive:
            names = {n[len(prefix):] for n in archive.namelist()}
            self.assertEqual(names, {'Outbreak.Launcher.exe', 'XINPUT1_4.dll', 'reo-movie-check.exe',
                                     'Assets/font.ttf', 'build-inputs.zip', 'distribution.json',
                                     'package-manifest.json', 'THIRD-PARTY-NOTICES.txt', 'README.md',
                                     'REQUIREMENTS.md', 'recomplauncher.json', 'LICENSE', 'NOTICE.md',
                                     'PATCH_NOTES.md', 'LICENSES/MIT.txt', 'LICENSES/Runtime-NOTICES.TXT',
                                     'network-server/server-manifest.json',
                                     'network-server/source/run.py', 'network-server/requirements.txt',
                                     'network-server/README.md'})
            # A licence the repository ships is packaged once, from the repository.
            self.assertEqual(archive.read(prefix + 'LICENSES/MIT.txt'), b'mit\n')
            dist = json.loads(archive.read(prefix + 'distribution.json'))
            listing = json.loads(archive.read(prefix + 'package-manifest.json'))
            readme = archive.read(prefix + 'README.md').decode()
            game = archive.read(prefix + 'build-inputs.zip')
        # What a v1.x updater requires before it installs a Windows package (Updates.Validate).
        self.assertEqual((dist['format'], dist['updateFormat'], dist['installMode'], dist['platform'],
                          dist['source'], dist['version'], dist['layout']),
                         (2, 2, 'local-build', 'win-x64', 'https://github.com/slurrps-mcgee/reo', '2.0.0',
                          'self-contained-single-file'))
        self.assertTrue(dist['serverSourceBundled'])
        self.assertFalse(dist['bundledServer'])
        self.assertEqual((dist['gameSource'], dist['gameSourceSha256'], dist['gameBuild']),
                         ('build-inputs.zip', hashlib.sha256(game).hexdigest(), 'tools/windows/build.py'))
        self.assertNotIn('kitSha256', dist)
        self.assertEqual({item['path'] for item in listing}, names - {'package-manifest.json'})
        self.assertIn('(network-server/README.md)', readme)
        self.assertIn(f'(https://github.com/owner/repo/blob/{self.sha}/docs/LOCAL_BUILDS.md)', readme)
        with zipfile.ZipFile(io.BytesIO(game)) as inner:
            files = {n for n in inner.namelist() if not n.endswith('/')}
        self.assertIn('tools/windows/build.py', files)
        self.assertIn('launcher/native.manifest', files)
        self.assertNotIn('launcher/Main.cs', files)

    def test_windows_package_refuses_missing_server_helpers_and_changed_files(self):
        with self.assertRaisesRegex(ValueError, '--server'):
            with self.env():
                release.package_platform(self.source, self.root / 'w0', 'win-x64', self.launchers['win-x64'])
        (self.server / 'source/run.py').write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'Server package verification failed'):
            self.package('win-x64', 'w1')
        (self.server / 'source/run.py').write_bytes(b'print("server")\n')
        (self.launchers['win-x64'] / 'reo-movie-check.exe').unlink()
        with self.assertRaisesRegex(ValueError, 'missing reo-movie-check.exe'):
            self.package('win-x64', 'w2')
        (self.launchers['win-x64'] / 'reo-movie-check.exe').write_bytes(b'binary')
        package = self.package('win-x64', 'w3')
        prefix = package.name[:-len('.zip')] + '/'
        changed = self.root / 'changed.zip'
        with zipfile.ZipFile(package) as source, zipfile.ZipFile(changed, 'w') as target:
            for item in source.infolist():
                data = source.read(item)
                target.writestr(item, b'swapped' if item.filename == prefix + 'XINPUT1_4.dll' else data)
        with self.assertRaisesRegex(ValueError, 'inventory mismatch'):
            release.verify_platform_package(changed, self.TAG, True, self.sha, 'win-x64')

    def test_package_refuses_a_launcher_that_is_not_single_file(self):
        (self.launcher / 'Avalonia.Base.dll').write_bytes(b'x')
        with self.assertRaisesRegex(ValueError, 'single file'):
            self.package()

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
        windows = self.package('win-x64', 'work-windows-' + work.name)
        # No earlier release to compare the notes with (prepare reads the newest one).
        with self.env(), patch.object(release, 'api', return_value=[]):
            release.prepare(self.source, work)
            release.finalize(work, windows.parent, self.source)
        return windows.name

    def test_finalize_starts_the_plan_with_the_windows_package(self):
        work = self.root / 'release'
        name = self.make_plan(work)
        with self.env():
            plan = release.verified_plan(work)
        self.assertEqual([a['name'] for a in plan['assets']], [name, name + '.sha256'])
        self.assertEqual(plan['platforms'], ['win-x64'])
        notes = (work / 'release-notes.md').read_text()
        self.assertTrue(notes.startswith('Intro.\n\n## Fixes\n\n- Fixture notes' + release.BUILT_FROM))
        self.assertIn('<!-- reo:requires-rebuild -->', notes)
        self.assertIn('No game build is included', notes)

    def test_attach_adds_verified_packages_to_the_release_plan(self):
        extra = self.root / 'extra'
        extra.mkdir()
        for platform in ('linux-x64', 'osx-arm64'):
            package = self.package(platform, 'work-' + platform)
            for path in (package, package.parent / (package.name + '.sha256')):
                path.rename(extra / path.name)
        work = self.root / 'release'
        self.make_plan(work)
        with self.env():
            release.attach(work, extra, ['linux-x64', 'osx-arm64'], appimage=False)
            plan = release.verified_plan(work)
        self.assertEqual([a['name'] for a in plan['assets']],
                         ['RE-Outbreak-Enhanced-Linux-x64-v2.0.0-rc1.zip',
                          'RE-Outbreak-Enhanced-Linux-x64-v2.0.0-rc1.zip.sha256',
                          'RE-Outbreak-Enhanced-Windows-x64-v2.0.0-rc1.zip',
                          'RE-Outbreak-Enhanced-Windows-x64-v2.0.0-rc1.zip.sha256',
                          'RE-Outbreak-Enhanced-macOS-arm64-v2.0.0-rc1.zip',
                          'RE-Outbreak-Enhanced-macOS-arm64-v2.0.0-rc1.zip.sha256'])
        self.assertEqual(plan['platforms'], ['win-x64', 'linux-x64', 'osx-arm64'])
        self.assertIn('Linux x64 and macOS', (work / 'release-notes.md').read_text())

    def test_attach_refuses_missing_extra_tampered_and_foreign_packages(self):
        package = self.package()
        checksum = package.parent / (package.name + '.sha256')
        work = self.root / 'release'
        self.make_plan(work)
        with self.env(), self.assertRaisesRegex(ValueError, 'Missing platform package'):
            release.attach(work, package.parent, ['linux-x64', 'osx-arm64'], appimage=False)
        with self.env(), self.assertRaisesRegex(ValueError, 'Unexpected platform release files'):
            release.attach(work, package.parent, [], appimage=False)
        (package.parent / 'leftover.txt').write_text('x')
        with self.env(), self.assertRaisesRegex(ValueError, 'Unexpected platform release files'):
            release.attach(work, package.parent, ['linux-x64'], appimage=False)
        (package.parent / 'leftover.txt').unlink()
        with zipfile.ZipFile(package, 'a') as archive:
            archive.writestr('RE-Outbreak-Enhanced-Linux-x64-v2.0.0-rc1/extra.txt', 'tampered')
        with self.env(), self.assertRaisesRegex(ValueError, 'checksum mismatch'):
            release.attach(work, package.parent, ['linux-x64'], appimage=False)
        checksum.write_text(release.sha(package) + '  ' + package.name + '\n')
        with self.env(), self.assertRaisesRegex(ValueError, 'more than the launcher build'):
            release.attach(work, package.parent, ['linux-x64'], appimage=False)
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
            release.attach(work, package.parent, ['linux-x64'], appimage=False)
        self.assertEqual(sorted(p.name for p in (work / 'assets').iterdir()),
                         ['RE-Outbreak-Enhanced-Windows-x64-v2.0.0-rc1.zip',
                          'RE-Outbreak-Enhanced-Windows-x64-v2.0.0-rc1.zip.sha256'])

    # A stand-in for AppImage's type-2 runtime: an ELF64 header whose one section entry ends the
    # runtime, with the AppImage magic. Its SHA-256 replaces the pinned one for these tests.
    FAKE_RUNTIME = (b'\x7fELF\x02\x01\x01\x00AI\x02' + bytes(0x28 - 11) + struct.pack('<Q', 64) +
                    bytes(0x3A - 0x30) + struct.pack('<HH', 64, 1) + bytes(4)).ljust(128, b'\x00')

    def runtime(self):
        path = self.root / 'runtime-x86_64'
        path.write_bytes(self.FAKE_RUNTIME)
        pinned = patch.dict(release.APPIMAGE_RUNTIME, sha256=hashlib.sha256(self.FAKE_RUNTIME).hexdigest())
        pinned.start()
        self.addCleanup(pinned.stop)
        return path

    def test_appimage_file_system_starts_after_the_runtime(self):
        self.assertEqual(release.squashfs_offset(self.FAKE_RUNTIME + b'hsqs'), 128)
        with self.assertRaisesRegex(ValueError, 'type-2 AppImage'):
            release.squashfs_offset(b'\x7fELF\x02\x01\x01' + bytes(121))
        self.assertEqual(release.appimage_name(self.TAG), 'RE-Outbreak-Enhanced-Linux-x64-v2.0.0-rc1.AppImage')

    def test_appimage_needs_the_pinned_runtime_and_attach_needs_the_appimage(self):
        package = self.package()
        wrong = self.root / 'other-runtime'
        wrong.write_bytes(self.FAKE_RUNTIME)
        with self.env(), self.assertRaisesRegex(ValueError, 'not the pinned release'):
            release.package_appimage(self.source, package.parent, wrong)
        work = self.root / 'release'
        self.make_plan(work)
        with self.env(), self.assertRaisesRegex(ValueError, 'Missing AppImage'):
            release.attach(work, package.parent, ['linux-x64'])

    @unittest.skipUnless(shutil.which('mksquashfs') and shutil.which('unsquashfs'), 'needs squashfs-tools')
    def test_appimage_holds_the_linux_package_for_recomplauncher(self):
        package = self.package()
        runtime = self.runtime()
        with self.env():
            release.package_appimage(self.source, package.parent, runtime)
        image = package.parent / release.appimage_name(self.TAG)
        self.assertEqual((package.parent / (image.name + '.sha256')).read_text(),
                         release.sha(image) + '  ' + image.name + '\n')
        self.assertTrue(image.stat().st_mode & 0o100)
        self.assertEqual(image.read_bytes()[:128], self.FAKE_RUNTIME)
        self.assertFalse((package.parent / 'AppDir').exists())
        # The same commit gives the same image.
        again = self.package(work='work-again')
        with self.env():
            release.package_appimage(self.source, again.parent, runtime)
        self.assertEqual(release.sha(again.parent / image.name), release.sha(image))
        # attach adds it beside the Linux zip, re-verified, and the notes name it. In CI it
        # arrives through download-artifact, which drops the executable bit: still accepted.
        image.chmod(0o644)
        with self.assertRaisesRegex(ValueError, 'not executable'):
            release.verify_appimage(image, package)
        work = self.root / 'release'
        self.make_plan(work)
        with self.env():
            release.attach(work, package.parent, ['linux-x64'])
        self.assertIn(image.name, {p.name for p in (work / 'assets').iterdir()})
        self.assertIn('RecompLauncher installs ' + image.name, (work / 'release-notes.md').read_text())
        # An AppImage whose files differ from the Linux zip is refused.
        other = self.root / 'release-2'
        self.make_plan(other)
        changed = again.parent / 'changed.zip'
        with zipfile.ZipFile(again) as source, zipfile.ZipFile(changed, 'w') as target:
            for info in source.infolist():
                data = source.read(info)
                target.writestr(info, data + b'!' if info.filename.endswith('/LICENSE') else data)
        with self.assertRaisesRegex(ValueError, 'differs from the Linux package'):
            release.verify_appimage(again.parent / image.name, changed)
        data = bytearray(image.read_bytes())
        data[3] = 0
        tampered = self.root / 'tampered.AppImage'
        tampered.write_bytes(bytes(data))
        tampered.chmod(0o755)
        with self.assertRaisesRegex(ValueError, 'type-2 AppImage'):
            release.verify_appimage(tampered, package)

if __name__ == '__main__':
    unittest.main()

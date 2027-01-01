"""Image sources: official OTA discovery and the repository's community image list."""
import importlib.util
import json
import re
import tempfile
import threading
import unittest
from pathlib import Path
from unittest.mock import patch

spec = importlib.util.spec_from_file_location('catalog', Path(__file__).with_name('runtime-catalog.py'))
catalog = importlib.util.module_from_spec(spec)
spec.loader.exec_module(catalog)


def payload(channel='GAPPS', date=20260403, timestamp=1775208984):
    kind = 'vendor' if channel == 'MAINLINE' else 'system'
    directory = 'vendor/waydroid_x86_64' if kind == 'vendor' else 'system/lineage/waydroid_x86_64'
    filename = f'lineage-20.0-{date}-{channel}-waydroid_x86_64-{kind}.zip'
    return {'response': [{'datetime': timestamp, 'filename': filename, 'version': '20.0',
                          'romtype': channel, 'size': 100, 'id': 'a' * 64,
                          'url': f'https://sourceforge.net/projects/waydroid/files/images/{directory}/{filename}/download'}]}


class CatalogTests(unittest.TestCase):
    def test_selects_newest_not_first_and_rejects_untrusted_metadata(self):
        data = payload()
        data['response'].insert(0, payload(date=20250101, timestamp=1)['response'][0])
        self.assertEqual(catalog.latest(data, 'GAPPS')['published_at'], 1775208984)
        for field, value in [('url', 'https://example.com/image.zip'), ('filename', '../system.img'),
                             ('id', 'wrong'), ('size', True), ('size', 0), ('size', 9 * 1024**3),
                             ('datetime', 'now'), ('romtype', 'VANILLA'), ('version', '../20')]:
            with self.subTest(field=field, value=value):
                bad = payload(); bad['response'][0][field] = value
                with self.assertRaises(RuntimeError): catalog.latest(bad, 'GAPPS')
        for bad in ({}, {'response': []}, {'response': [None]}, []):
            with self.assertRaises(RuntimeError): catalog.latest(bad, 'GAPPS')

    def test_discovery_reports_download_only_and_does_not_claim_compatibility(self):
        with patch.object(catalog.platform, 'machine', return_value='x86_64'), patch.object(catalog, 'fetch', side_effect=payload):
            report = catalog.discover()
        self.assertEqual([item['flavor'] for item in report['variants']], ['VANILLA', 'GAPPS'])
        for item in report['variants']:
            self.assertEqual(item['download_bytes'], 200)
            self.assertNotIn('can_install', item)
        with patch.object(catalog.platform, 'machine', return_value='aarch64'), patch.object(catalog, 'fetch') as fetch:
            with self.assertRaises(RuntimeError): catalog.discover()
            fetch.assert_not_called()

    def test_status_never_fetches_and_refresh_is_deduplicated(self):
        state = catalog.Catalog()
        entered, release, finished = threading.Event(), threading.Event(), threading.Event()
        original = state.check
        def discover():
            entered.set(); release.wait(3); return {'variants': []}
        def check():
            try: original()
            finally: finished.set()
        with patch.object(catalog, 'discover', side_effect=discover) as fetch, patch.object(state, 'check', side_effect=check):
            self.assertEqual(state.request(False)['status'], 'Idle'); fetch.assert_not_called()
            self.assertEqual(state.request(True)['status'], 'Checking')
            self.assertTrue(entered.wait(2))
            self.assertEqual(state.request(True)['status'], 'Checking')
            release.set(); self.assertTrue(finished.wait(2)); self.assertEqual(fetch.call_count, 1)
        self.assertEqual(state.request(False)['status'], 'Ready')
        with self.assertRaises(RuntimeError): state.request(True)
        for bad in (1, None, 'true'):
            with self.assertRaises(RuntimeError): state.request(bad)

    def test_failure_keeps_previous_report_marked_failed(self):
        state = catalog.Catalog()
        state.state.update(status='Ready', report={'checked_at': 123})
        with patch.object(catalog, 'discover', side_effect=RuntimeError('Network unavailable')):
            state.check()
        self.assertEqual(state.request(False), {'status':'Failed', 'report':{'checked_at':123}, 'error':'Network unavailable'})

    def test_redirect_is_refused(self):
        with self.assertRaises(RuntimeError):
            catalog.NoRedirect().redirect_request(None, None, 302, '', {}, 'http://localhost/')

    def test_download_selection_is_pinned_and_requires_fresh_success(self):
        state = catalog.Catalog()
        with patch.object(catalog.platform, 'machine', return_value='x86_64'), patch.object(catalog, 'fetch', side_effect=payload):
            state.check()
        self.assertEqual(state.selection('GAPPS', 'a'*64, 'a'*64)['flavor'], 'GAPPS')
        for args in (('GAPPS', 'b'*64, 'a'*64), ('OTHER', 'a'*64, 'a'*64)):
            with self.assertRaises(RuntimeError): state.selection(*args)
        state.state['report']['checked_at'] -= 3601
        with self.assertRaises(RuntimeError): state.selection('GAPPS', 'a'*64, 'a'*64)

    def community(self, **changes):
        files = {kind: {'filename': kind + '.zip', 'sha256': letter * 64, 'bytes': 10,
                        'url': 'https://github.com/example/builds/releases/download/1/' + kind + '.zip'}
                 for kind, letter in (('system', 'c'), ('vendor', 'd'))}
        return {'schema': 1, 'images': [dict({'id': 'example-17', 'name': 'Example 17', 'publisher': 'Example',
                                              'android': '17', 'google': False, 'min_version': '0.1.16', **files}, **changes)]}

    def test_repository_image_list_is_valid_and_version_matches_the_workspace(self):
        root = Path(__file__).resolve().parents[1]
        listed = catalog.community_images(json.loads((root / 'catalog/images.json').read_text()))
        self.assertTrue(listed)
        for item in listed:
            self.assertNotIn(item['id'].upper(), ('VANILLA', 'GAPPS', 'CUSTOM'))
            self.assertTrue(item['compatible'], item['id'])  # this tree runs what it lists
        workspace = re.search(r'^version = "([^"]+)"', (root / 'Cargo.toml').read_text(), re.M).group(1)
        self.assertEqual(catalog.VERSION, workspace)
        self.assertTrue(catalog.COMMUNITY_URL.startswith('https://raw.githubusercontent.com/anvildroid/anvildroid/main/'))

    def test_community_entry_for_a_newer_app_is_listed_as_needing_an_update(self):
        # A pre-release build offers what its final version offers.
        self.assertEqual(catalog.version_key('0.2.4-rc.1'), (0, 2, 4))
        self.assertTrue(catalog.community_images(self.community(min_version='0.2.0'), '0.2.0-beta.3')[0]['compatible'])
        with self.assertRaises(RuntimeError): catalog.version_key('0.2.4-rc')
        newer = catalog.community_images(self.community(min_version='0.2.0'), '0.1.16')[0]
        self.assertEqual((newer['compatible'], newer['min_version'], newer['download_bytes']), (False, '0.2.0', 20))
        self.assertTrue(catalog.community_images(self.community(min_version='0.2.0'), '0.10.0')[0]['compatible'])
        self.assertTrue(catalog.community_images(self.community(), '0.1.16')[0]['compatible'])

    def test_community_list_rejects_untrusted_or_malformed_entries(self):
        good = self.community()['images'][0]
        bad_file = lambda **changes: {'system': dict(good['system'], **changes)}
        for changes in ({'id': 'VANILLA'}, {'min_version': 'latest'}, {'google': 'yes'}, {'name': ''}, {'android': 'x'},
                        bad_file(url='https://evil.test/builds/releases/download/1/system.zip'),
                        bad_file(url='http://github.com/example/builds/releases/download/1/system.zip'),
                        bad_file(url='https://github.com/example/builds/releases/download/1/other.zip'),
                        bad_file(url='https://github.com/example/builds/raw/main/system.zip'),
                        bad_file(sha256='c' * 63), bad_file(bytes=0), {'vendor': None}):
            with self.subTest(changes=changes), self.assertRaises(RuntimeError):
                catalog.community_images(self.community(**changes))
        with self.assertRaisesRegex(RuntimeError, 'newer AnvilDroid'):
            catalog.community_images({'schema': 2, 'images': []})
        duplicate = self.community(); duplicate['images'] *= 2
        with self.assertRaises(RuntimeError): catalog.community_images(duplicate)

    def checked(self, community):
        state = catalog.Catalog()
        fetch = lambda channel: community if channel == 'COMMUNITY' else payload(channel)
        with patch.object(catalog.platform, 'machine', return_value='x86_64'), patch.object(catalog, 'fetch', side_effect=fetch):
            state.check()
        return state

    def test_community_selection_follows_the_checked_list_and_refuses_images_needing_an_update(self):
        state = self.checked(self.community())
        self.assertIsNone(state.state['report']['community_error'])
        chosen = state.selection('example-17', 'c' * 64, 'd' * 64)
        self.assertEqual((chosen['flavor'], chosen['custom_name']), ('CUSTOM', 'Example 17 (Example)'))
        with self.assertRaisesRegex(RuntimeError, 'changed'): state.selection('example-17', 'b' * 64, 'd' * 64)
        state.state['report']['checked_at'] -= 3601
        with self.assertRaises(RuntimeError): state.selection('example-17', 'c' * 64, 'd' * 64)
        newer = self.checked(self.community(min_version='99.0'))
        with self.assertRaisesRegex(RuntimeError, 'needs AnvilDroid 99.0'): newer.selection('example-17', 'c' * 64, 'd' * 64)

    def test_unreadable_community_list_keeps_official_images_available(self):
        state = self.checked({'schema': 1, 'images': 'broken'})
        report = state.request(False)
        self.assertEqual((report['status'], report['report']['community']), ('Ready', []))
        self.assertIn('Invalid', report['report']['community_error'])
        self.assertEqual(state.selection('GAPPS', 'a' * 64, 'a' * 64)['flavor'], 'GAPPS')

    def test_last_check_is_kept_across_restarts_as_a_previous_result(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'image-catalog.json'
            self.assertIsNone(catalog.Catalog(path).request(False)['report'])
            fetch = lambda channel: self.community(min_version='99.0.0') if channel == 'COMMUNITY' else payload(channel)
            first = catalog.Catalog(path)
            with patch.object(catalog.platform, 'machine', return_value='x86_64'), patch.object(catalog, 'fetch', side_effect=fetch):
                first.check()
            self.assertEqual(path.stat().st_mode & 0o777, 0o600)
            with patch.object(catalog, 'fetch', side_effect=AssertionError('no network')):
                shown = catalog.Catalog(path).request(False)
                self.assertEqual((shown['status'], shown['report']['variants']), ('Idle', first.state['report']['variants']))
                self.assertFalse(shown['report']['community'][0]['compatible'])
                # After an app update the same stored list is judged again.
                with patch.object(catalog, 'VERSION', '99.0.0'):
                    self.assertTrue(catalog.Catalog(path).request(False)['report']['community'][0]['compatible'])
                # A download still needs a current check.
                with self.assertRaisesRegex(RuntimeError, 'Check official images again'):
                    catalog.Catalog(path).selection('GAPPS', 'a' * 64, 'a' * 64)

    def test_untrusted_or_damaged_saved_check_is_ignored(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'image-catalog.json'
            for text, mode in (('{broken', 0o600), ('{"checked_at": 1}', 0o600), ('[]', 0o600),
                               ('{"checked_at": 1, "variants": [], "community": [{"id": "x", "system": {}, "vendor": {}}]}', 0o600),
                               ('{"checked_at": 1, "variants": [], "community": []}', 0o644)):
                path.write_text(text); path.chmod(mode)
                with self.subTest(text=text, mode=mode): self.assertIsNone(catalog.Catalog(path).request(False)['report'])
            path.unlink(); path.symlink_to('/etc/hostname')
            self.assertIsNone(catalog.Catalog(path).request(False)['report'])


if __name__ == '__main__': unittest.main()

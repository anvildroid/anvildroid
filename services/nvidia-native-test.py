#!/usr/bin/python3
"""Inert tests for the native NVIDIA backend: no GPU, network or root needed."""
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock
import zipfile

HERE = Path(__file__).parent


def load(name):
    spec = importlib.util.spec_from_file_location(name.replace('-', '_'), HERE / (name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


gpu = load('runtime-gpu')
native = gpu.nvidia_native
IMAGE_BYTES = b'vendor image\n' * 4096


def archive_bytes(name='vendor.img', data=IMAGE_BYTES):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, 'w', zipfile.ZIP_DEFLATED) as bundle:
        bundle.writestr(name, data)
    return buffer.getvalue()


class Pinned(unittest.TestCase):
    """Replace the 650 MB pins with a small image owned by the test user."""
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.store = Path(self.directory.name)
        self.zip = archive_bytes()
        patches = [
            mock.patch.dict(native.IMAGE, {'sha256': hashlib.sha256(IMAGE_BYTES).hexdigest(), 'bytes': len(IMAGE_BYTES)}),
            mock.patch.dict(native.ARCHIVE, {'sha256': hashlib.sha256(self.zip).hexdigest(), 'bytes': len(self.zip)}),
            mock.patch.object(native, 'OWNER', os.getuid()),
        ]
        for patch in patches:
            patch.start()
            self.addCleanup(patch.stop)
        self.addCleanup(self.directory.cleanup)

    def install(self):
        source = self.store / 'source.img'
        source.write_bytes(IMAGE_BYTES)
        return native.install_image(source, self.store)


class SelectionTests(unittest.TestCase):
    def test_only_maxwell_pascal_and_volta_use_the_native_driver(self):
        for device, legacy in (('0x1c8d', True),   # GTX 1050
                               ('0x1c03', True),   # GTX 1060
                               ('0x1340', True),   # first Maxwell
                               ('0x1d81', True),   # Titan V
                               ('0x1f08', False),  # RTX 2060
                               ('0x2182', False),  # GTX 1660 Ti
                               ('0x0fc6', False),  # Kepler: no backend at all
                               (None, False), ('junk', False)):
            self.assertEqual(native.legacy_gpu(device), legacy, device)
            self.assertEqual(native.selected(device, forced=''), legacy, device)

    def test_override_wins_but_only_from_a_safe_file(self):
        self.assertTrue(native.selected('0x1f08', forced='native'))
        self.assertFalse(native.selected('0x1c8d', forced='venus'))
        with tempfile.TemporaryDirectory() as directory, mock.patch.object(native, 'OWNER', os.getuid()):
            path = Path(directory) / 'nvidia-backend'
            path.write_text('native\n')
            path.chmod(0o644)
            self.assertEqual(native.override(path), 'native')
            path.chmod(0o666)
            self.assertIsNone(native.override(path))
            path.chmod(0o644)
            path.write_text('prolapse\n')
            self.assertIsNone(native.override(path))
            self.assertIsNone(native.override(Path(directory) / 'missing'))

    def test_driver_reports_module_flavour(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'proc/driver/nvidia').mkdir(parents=True)
            version = root / 'proc/driver/nvidia/version'
            version.write_text('NVRM version: NVIDIA UNIX x86_64 Kernel Module  580.119.02  Tue\n')
            self.assertEqual(native.driver(root), ((580, 119, 2), False))
            version.write_text('NVRM version: NVIDIA UNIX Open Kernel Module for x86_64  615.71.09  Release\n')
            self.assertEqual(native.driver(root), ((615, 71, 9), True))
            version.unlink()
            self.assertEqual(native.driver(root), (None, False))


class PreflightTests(Pinned):
    def host(self, version='580.119.02', modeset='Y'):
        root = self.store / 'host'
        (root / 'proc/driver/nvidia').mkdir(parents=True, exist_ok=True)
        (root / 'sys/module/nvidia_drm/parameters').mkdir(parents=True, exist_ok=True)
        (root / 'proc/driver/nvidia/version').write_text(f'NVRM version: NVIDIA UNIX x86_64 Kernel Module  {version}  Tue\n')
        (root / 'sys/module/nvidia_drm/parameters/modeset').write_text(modeset + '\n')
        return root

    def statuses(self, report):
        return {check['id']: check['status'] for check in report['checks']}

    def test_ready_host_only_lacks_the_image_until_it_is_installed(self):
        report = native.preflight(self.host(), store=self.store)
        self.assertEqual(self.statuses(report), {'kernel_module': 'ok', 'driver': 'ok', 'modeset': 'ok', 'image': 'missing'})
        self.assertTrue(native.prerequisites_ready(report))
        self.assertFalse(native.ready(report))
        self.install()
        self.assertTrue(native.ready(native.preflight(self.host(), store=self.store)))

    def test_unsupported_driver_and_modeset_block(self):
        for version in ('470.256.02', '535.183.01', '620.10'):
            report = native.preflight(self.host(version), store=self.store)
            self.assertEqual(self.statuses(report)['driver'], 'blocked', version)
            self.assertFalse(native.prerequisites_ready(report))
        report = native.preflight(self.host(modeset='N'), store=self.store)
        self.assertEqual(self.statuses(report)['modeset'], 'blocked')
        self.assertIn('modeset', report['detail'])


class ImageTests(Pinned):
    def test_install_records_the_image_and_survives_a_copy(self):
        self.assertIsNone(native.installed(self.store))
        image = self.install()
        self.assertEqual(native.installed(self.store), image)
        self.assertEqual(image.stat().st_mode & 0o777, 0o600)
        # A cache move copies with timestamps (cp -a): still the same image.
        other = self.store / 'moved'
        other.mkdir()
        for name in (native.IMAGE_NAME, native.RECORD_NAME):
            target = other / name
            target.write_bytes((self.store / name).read_bytes())
            target.chmod(0o600)
            info = (self.store / name).stat()
            os.utime(target, ns=(info.st_atime_ns, info.st_mtime_ns))
        self.assertIsNotNone(native.installed(other))

    def test_changed_or_exposed_image_is_not_installed(self):
        image = self.install()
        image.chmod(0o644)
        self.assertIsNone(native.installed(self.store))
        image.chmod(0o600)
        self.assertIsNotNone(native.installed(self.store))
        image.write_bytes(IMAGE_BYTES)  # rewritten: new timestamp
        os.utime(image, ns=(1, 1))
        self.assertIsNone(native.installed(self.store))

    def test_wrong_image_is_refused(self):
        source = self.store / 'source.img'
        source.write_bytes(IMAGE_BYTES[:-1] + b'X')
        with self.assertRaisesRegex(RuntimeError, 'pinned release'):
            native.install_image(source, self.store)
        self.assertIsNone(native.installed(self.store))

    def test_remove(self):
        self.install()
        native.remove_image(self.store)
        self.assertIsNone(native.installed(self.store))
        native.remove_image(self.store)

    def test_archive_must_hold_exactly_the_image(self):
        for data in (archive_bytes('other.img'), archive_bytes(data=IMAGE_BYTES + b'x')):
            archive = self.store / 'a.zip'
            archive.write_bytes(data)
            with self.assertRaisesRegex(RuntimeError, 'Unexpected'):
                native.extract_image(archive, self.store / 'out', lambda: False)
        buffer = io.BytesIO()
        with zipfile.ZipFile(buffer, 'w') as bundle:
            bundle.writestr('vendor.img', IMAGE_BYTES)
            bundle.writestr('extra', b'1')
        (self.store / 'a.zip').write_bytes(buffer.getvalue())
        with self.assertRaisesRegex(RuntimeError, 'Unexpected'):
            native.extract_image(self.store / 'a.zip', self.store / 'out', lambda: False)

    def test_download_follows_only_github_hosts(self):
        native.trusted_url(native.ARCHIVE['url'])
        native.trusted_url('https://release-assets.githubusercontent.com/x')
        for url in ('http://github.com/x', 'https://github.com.evil.example/x', 'https://user@github.com/x',
                    'https://github.com:8443/x', 'https://example.org/x'):
            with self.assertRaises(RuntimeError):
                native.trusted_url(url)


class InstallerTests(Pinned):
    def installer(self, payload=None, fail=None):
        payload = self.zip if payload is None else payload

        def fetch(destination, cancel, progress):
            if fail: raise RuntimeError(fail)
            Path(destination).write_bytes(payload)
            progress(len(payload))
        return native.Installer(self.store, fetch=fetch)

    def finish(self, installer):
        installer.thread.join(timeout=20)
        return installer.status()

    def leftovers(self):
        return sorted(path.name for path in self.store.iterdir() if path.name.startswith(native.PART_PREFIX))

    def test_download_installs_and_cleans_up(self):
        installer = self.installer()
        self.assertFalse(installer.status()['installed'])
        installer.start()
        status = self.finish(installer)
        self.assertEqual((status['status'], status['installed'], status['error']), ('Idle', True, None))
        self.assertEqual(self.leftovers(), [])
        self.assertEqual(installer.start()['status'], 'Idle')  # already there: nothing to do
        self.assertFalse(installer.remove()['installed'])

    def test_failed_download_reports_and_leaves_nothing(self):
        installer = self.installer(fail='network down')
        installer.start()
        status = self.finish(installer)
        self.assertEqual((status['status'], status['installed'], status['error']), ('Failed', False, 'network down'))
        self.assertEqual(self.leftovers(), [])

    def test_archive_with_other_contents_is_not_installed(self):
        installer = self.installer(payload=archive_bytes(data=b'not the image'))
        installer.start()
        status = self.finish(installer)
        self.assertEqual((status['status'], status['installed']), ('Failed', False))
        self.assertEqual(self.leftovers(), [])

    def test_stale_parts_are_removed_at_start(self):
        (self.store / (native.PART_PREFIX + 'archive.part')).write_bytes(b'x')
        self.installer()
        self.assertEqual(self.leftovers(), [])

    def test_fetch_checks_size_and_hash(self):
        class Response(io.BytesIO):
            read1 = io.BytesIO.read
            def __enter__(self): return self
            def __exit__(self, *exc): return False

        class Opener:
            def __init__(self, data): self.data = data
            def open(self, request, timeout): return Response(self.data)
        target = self.store / 'download'
        native.fetch_archive(target, lambda: False, lambda received: None, Opener(self.zip))
        self.assertEqual(target.read_bytes(), self.zip)
        for data, message in ((self.zip[:-1], 'interrupted'), (self.zip + b'x', 'exceeded'),
                              (self.zip[:-1] + bytes([self.zip[-1] ^ 1]), 'pinned release')):
            with self.assertRaisesRegex(RuntimeError, message):
                native.fetch_archive(target, lambda: False, lambda received: None, Opener(data))
        with self.assertRaisesRegex(RuntimeError, 'Cancelled'):
            native.fetch_archive(target, lambda: True, lambda received: None, Opener(self.zip))


class GuestTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)

    def vendor(self):
        vendor = self.root / 'vendor'
        for relative in ('lib64/hw/vulkan.nvidia.so', 'lib/hw/vulkan.nvidia.so', 'lib64/egl/libEGL_angle.so',
                         'lib64/hw/hwcomposer.waydroid.so', 'lib64/hw/gralloc.minigbm_gbm_mesa.so',
                         native.MEDIA_RC, native.MEDIA_VINTF):
            (vendor / relative).parent.mkdir(parents=True, exist_ok=True)
            (vendor / relative).write_text('x')
        (vendor / native.MEDIA_RC).write_text(
            f'# comment\nservice {native.MEDIA_SERVICE} /odm/bin/hw/service\n    class hal\n    user mediacodec\n')
        (vendor / 'build.prop').write_text(''.join(f'{k}={v}\n' for k, v in native.IMAGE_PROPERTIES.items()))
        return vendor

    def test_vendor_identity_and_contents(self):
        vendor = self.vendor()
        native.check_vendor(vendor)
        (vendor / 'lib/hw/vulkan.nvidia.so').unlink()
        with self.assertRaisesRegex(RuntimeError, 'incomplete'):
            native.check_vendor(vendor)
        vendor = self.vendor()
        (vendor / 'build.prop').write_text('ro.vendor.nvidia_prolapse.version=v9.9.9\n')
        with self.assertRaisesRegex(RuntimeError, 'identity'):
            native.check_vendor(vendor)

    def test_only_android_13_with_the_waydroid_display_abi(self):
        system = self.root / 'system'
        (system / 'system/bin').mkdir(parents=True)
        (system / 'system/bin/surfaceflinger').write_bytes(b'..vendor.waydroid.display@1.0..')
        (system / 'system/build.prop').write_text('ro.build.version.sdk=33\n')
        native.check_system(system)
        (system / 'system/build.prop').write_text('ro.build.version.sdk=36\n')
        with self.assertRaisesRegex(RuntimeError, 'Android 13'):
            native.check_system(system)
        (system / 'system/build.prop').write_text('ro.build.version.sdk=33\n')
        (system / 'system/bin/surfaceflinger').write_bytes(b'stock')
        with self.assertRaisesRegex(RuntimeError, 'display ABI'):
            native.check_system(system)

    def test_codec_service_runs_once_and_no_codec2_hal_is_declared(self):
        vendor = self.vendor()
        files = dict((target, source) for source, target in native.no_decode_files(vendor, self.root / 'state'))
        self.assertEqual(set(files), {native.MEDIA_RC, native.MEDIA_VINTF})
        rc = files[native.MEDIA_RC].read_text()
        self.assertTrue(rc.startswith((vendor / native.MEDIA_RC).read_text()))
        self.assertEqual(rc.count('oneshot'), 1)
        self.assertNotIn('<hal', files[native.MEDIA_VINTF].read_text())
        (vendor / native.MEDIA_RC).write_text('service other /bin/x\n')
        with self.assertRaisesRegex(RuntimeError, 'Codec2'):
            native.no_decode_files(vendor, self.root / 'state')

    def test_properties_replace_other_renderers(self):
        props = native.properties(['ro.hardware.egl=mesa', 'ro.hardware.vulkan=virtio', 'mesa.vn.debug=vtest',
                                   'gralloc.gbm.device=/dev/dri/renderD128', 'keep=1',
                                   'debug.hwui.renderer=skiavk'], '/dev/dri/renderD129')
        values = dict(p.split('=', 1) for p in props)
        self.assertEqual(len(values), len(props))
        self.assertEqual(values['keep'], '1')
        self.assertEqual((values['ro.hardware.vulkan'], values['ro.hardware.egl'], values['gralloc.gbm.device'],
                          values['ro.zygote.disable_gl_preload']),
                         ('nvidia', 'angle', '/dev/dri/renderD129', 'true'))
        self.assertNotIn('mesa.vn.debug', values)
        self.assertNotIn('debug.hwui.renderer', values)

    def test_device_nodes_must_all_exist(self):
        dev = self.root / 'dev'
        dev.mkdir()
        with self.assertRaisesRegex(RuntimeError, 'device nodes are missing'):
            native.device_nodes(dev)


class GpuSelectionTests(unittest.TestCase):
    PASCAL = {'node': '/dev/dri/renderD129', 'driver': 'nvidia', 'vendor_id': '0x10de', 'device_id': '0x1c8d',
              'name': 'GTX 1050', 'identity': '/sys/pascal', 'available': True}
    TURING = dict(PASCAL, node='/dev/dri/renderD130', device_id='0x1f08', identity='/sys/turing')

    def patched(self, devices, image=None, venus_ready=True, native_ready=True):
        stack = [mock.patch.object(gpu, 'inventory', return_value=[dict(d) for d in devices]),
                 mock.patch.object(native, 'override', return_value=None),
                 mock.patch.object(native, 'installed', return_value=image),
                 mock.patch.object(gpu, 'choose', side_effect=lambda node: {'node': node}),
                 mock.patch.object(gpu.nvidia, 'preflight', return_value={'checks': [], 'detail': 'venus'}),
                 mock.patch.object(gpu, 'nvidia_ready', return_value=venus_ready),
                 mock.patch.object(native, 'preflight', return_value={
                     'checks': [{'id': 'driver', 'status': 'ok' if native_ready else 'blocked'},
                                {'id': 'image', 'status': 'ok' if image else 'missing'}], 'detail': 'native'})]
        for patch in stack:
            patch.start()
            self.addCleanup(patch.stop)

    def test_backend_follows_the_gpu_generation(self):
        self.patched([self.PASCAL, self.TURING])
        self.assertTrue(gpu.is_nvidia_native(self.PASCAL['node']))
        self.assertFalse(gpu.is_nvidia_native(self.TURING['node']))
        self.assertTrue(gpu.is_nvidia(self.PASCAL['node']))

    def test_automatic_never_puts_a_pascal_gpu_on_venus(self):
        self.patched([self.PASCAL])
        self.assertIsNone(gpu.automatic_device())            # no driver image: software
        self.patched([self.PASCAL], image=Path('/image'))
        self.assertEqual(gpu.automatic_device(sdk=33)['node'], self.PASCAL['node'])
        self.assertIsNone(gpu.automatic_device(sdk=36))      # the image is Android 13 only
        self.assertIsNone(gpu.automatic_device(sdk=33, include_native=False))  # System Waydroid
        self.patched([self.TURING])
        self.assertEqual(gpu.automatic_device(sdk=36)['node'], self.TURING['node'])

    def test_info_names_the_backend_and_what_is_missing(self):
        with tempfile.TemporaryDirectory() as directory:
            instance = Path(directory)
            (instance / 'support').mkdir()
            (instance / 'support/compatibility.json').write_text(json.dumps({'sdk': 33}))
            self.patched([self.PASCAL, self.TURING])
            report = gpu.info(instance)
            pascal, turing = report['devices']
            self.assertEqual((pascal['backend'], turing['backend']), ('nvidia-native', 'nvidia-venus'))
            self.assertTrue(pascal['selectable'])            # the image is a later, separate download
            self.assertIn('native', pascal['reason'])
            self.assertIsNotNone(report['nvidia_native'])
            (instance / 'support/compatibility.json').write_text(json.dumps({'sdk': 36}))
            pascal = gpu.info(instance)['devices'][0]
            self.assertFalse(pascal['selectable'])
            self.assertIn('Android 13', pascal['reason'])

    def test_blocked_host_is_not_selectable(self):
        with tempfile.TemporaryDirectory() as directory:
            self.patched([self.PASCAL], native_ready=False)
            self.assertFalse(gpu.info(Path(directory))['devices'][0]['selectable'])

    def test_properties_follow_the_backend(self):
        self.patched([self.PASCAL, self.TURING])
        self.assertIn('ro.hardware.vulkan=nvidia', gpu.properties([], self.PASCAL['node']))
        self.assertIn('ro.hardware.vulkan=virtio', gpu.properties([], self.TURING['node']))


if __name__ == '__main__':
    unittest.main()

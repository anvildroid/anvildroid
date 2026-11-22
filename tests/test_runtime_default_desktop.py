"""Default Desktop install uses a real JSON backup and publishes trusted assets."""
import hashlib
import importlib.util
import json
import os
import shutil
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec=importlib.util.spec_from_file_location('existing',Path(__file__).resolve().parents[1]/'services/runtime-existing.py')
existing=importlib.util.module_from_spec(spec);spec.loader.exec_module(existing)

class DefaultDesktopInstall(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name);self.work=self.root/'waydroid';self.store=self.root/'controller'
        self.store.mkdir();self.work.mkdir()
        self.runtime=existing.ExistingRuntime(self.store,self.work)
        state=patch.object(self.runtime,'state',return_value='STOPPED');state.start();self.addCleanup(state.stop)
        reader=patch.object(self.runtime,'read',side_effect=lambda p:p.read_text());reader.start();self.addCleanup(reader.stop)

    def test_desktop_install_persists_backup_manifest_and_overlay(self):
        root = self.work / 'rootfs'
        init = root / 'system/etc/init/init.waydroid.rc'; init.parent.mkdir(parents=True)
        init.write_text('service vendor.hwcomposer-2-1 /vendor/bin/hw/android.hardware.graphics.composer@2.1-service --desktop_file_hint=Waydroid.desktop\n')
        framework = root / 'system/framework/framework-res.apk'; framework.parent.mkdir(parents=True)
        framework.write_bytes(b'fixture framework')
        assets = self.root / 'assets'; (assets / 'provision').mkdir(parents=True)
        (assets / 'provision/framework-res.apk.sha256').write_text(hashlib.sha256(framework.read_bytes()).hexdigest())
        paths = {}
        # The host keyboard APK is part of the overlay like the bridge.
        for index, name in enumerate(existing.DESKTOP_ASSETS | existing.KEYMAP_ASSETS | existing.IME_ASSETS):
            path = assets / ('asset-' + str(index)); path.write_bytes(name.encode()); paths[name] = path
        bridge = self.work / 'overlay/vendor/lib64/libanvildroid-window.so'; bridge.parent.mkdir(parents=True)
        bridge.write_bytes(b'previous bridge')
        with patch.object(existing, 'ASSETS', assets), patch.object(existing, 'DESKTOP_ASSETS', paths),\
             patch.object(existing, 'KEYMAP_ASSETS', {}), patch.object(existing, 'IME_ASSETS', {}):
            result = self.runtime.enable_desktop()
        self.assertTrue(result['bridge_installed'])
        backups = list(self.store.glob('existing-desktop-backup-*')); self.assertEqual(len(backups), 1)
        manifest = json.loads((backups[0] / 'manifest.json').read_text())
        self.assertEqual(set(manifest['files']), set(paths) | {'system/etc/init/init.waydroid.rc'})
        self.assertIn('system/app/AnvilDroidIme/AnvilDroidIme.apk', paths)
        self.assertIsInstance(manifest['created_at'], float)
        self.assertEqual((backups[0] / 'vendor/lib64/libanvildroid-window.so').read_bytes(), b'previous bridge')
        for name, source in paths.items():self.assertEqual((self.work / 'overlay' / name).read_bytes(), source.read_bytes())
        self.assertIn('    setenv ANVILDROID_RUNTIME_ID default\n', (self.work / 'overlay/system/etc/init/init.waydroid.rc').read_text())


class DefaultKeymapReceiver(unittest.TestCase):
    def launch(self, classpath):
        runtime = existing.ExistingRuntime(Path(tempfile.mkdtemp()), Path('/nonexistent-waydroid'))
        self.addCleanup(shutil.rmtree, runtime.store)
        started = []
        def android(*args):
            if args[-1] == '/proc/net/unix': return '0: 00000002 @scrcpy_00000000' if started else ''
            return classpath
        class Process:
            def __init__(self, command, **_): started.append(command)
            def poll(self): return None
        with patch.object(runtime, 'android', side_effect=android), patch.object(existing.subprocess, 'Popen', Process):
            runtime.ensure_keymap_receiver()
        return started[0]

    def test_android_16_receiver_gets_the_compiler_classpath(self):
        command = self.launch('export BOOTCLASSPATH /apex/a/core.jar:/system/framework/x.jar\n'
                              'export DEX2OATBOOTCLASSPATH /apex/a/core.jar\n'
                              'export SYSTEMSERVERCLASSPATH /system/framework/services.jar\n')
        self.assertIn('BOOTCLASSPATH=/apex/a/core.jar:/system/framework/x.jar', command)
        self.assertIn('DEX2OATBOOTCLASSPATH=/apex/a/core.jar', command)

    def test_android_13_classpath_without_compiler_entry_still_starts(self):
        command = self.launch('export BOOTCLASSPATH /apex/a/core.jar\n')
        self.assertFalse(any(str(part).startswith('DEX2OATBOOTCLASSPATH=') for part in command))

    def test_unsafe_compiler_classpath_is_refused(self):
        with self.assertRaisesRegex(RuntimeError, 'boot classpath'):
            self.launch('export BOOTCLASSPATH /apex/a/core.jar\nexport DEX2OATBOOTCLASSPATH /data/evil.jar\n')


COMPOSERS = (existing.DESKTOP_COMPOSER + '    override\n    class hal animation\n\n'
             'service vendor.hwcomposer-2-4 /vendor/bin/hw/android.hardware.graphics.composer@2.4-service\n'
             '    override\n    disabled\n')


class DesktopInitFromImage(unittest.TestCase):
    def test_bridge_joins_the_image_script_and_keeps_its_own_services(self):
        text = existing.ExistingRuntime.desktop_init(COMPOSERS)
        self.assertEqual(text.count(existing.DESKTOP_PRELOAD), 1)
        self.assertIn(existing.DESKTOP_COMPOSER + existing.DESKTOP_PRELOAD, text)
        # Android 16 images disable their second composer here; that must survive.
        self.assertIn('composer@2.4-service\n    override\n    disabled\n', text)
        self.assertEqual(existing.ExistingRuntime.desktop_init(text).count(existing.DESKTOP_PRELOAD), 1)

    def test_image_without_the_desktop_composer_is_unsupported(self):
        self.assertIsNone(existing.ExistingRuntime.desktop_init('service vendor.hwcomposer-2-4 /x\n'))

    @unittest.skipUnless(os.geteuid() == 0, 'Replacement images must be root-owned')
    def test_reinstall_rebuilds_the_desktop_script_from_the_new_image(self):
        root = Path(tempfile.mkdtemp()); self.addCleanup(shutil.rmtree, root)
        work = root / 'waydroid'; store = root / 'controller'; store.mkdir(); work.mkdir()
        runtime = existing.ExistingRuntime(store, work)
        data = root / 'userdata'; data.mkdir(); info = data.stat()
        saved = {'owner_uid': 1000, 'data_path': str(data), 'data_identity': {'device': info.st_dev, 'inode': info.st_ino}}
        images = root / 'images'; images.mkdir()
        for name in ('system.img', 'vendor.img'):
            (images / name).write_bytes(b'image'); os.chmod(images / name, 0o600)
        overlay_init = work / 'overlay' / existing.DESKTOP_INIT; overlay_init.parent.mkdir(parents=True)
        overlay_init.write_text('written for the previous image\n')
        for case, new_text in (('supported', 'from the new image\n'), ('unsupported', None)):
            with self.subTest(case), patch.object(runtime, 'authorize', return_value=({}, saved)),\
                 patch.object(runtime, 'stopped'), patch.object(runtime, 'desktop_overlay', return_value=True),\
                 patch.object(runtime, 'image_desktop_init', return_value=new_text) as read_image,\
                 patch.object(existing.arm, 'ensure_default_archive'), patch.object(runtime, 'apply_defaults'),\
                 patch.object(runtime, 'record', return_value={}), patch.object(runtime, 'saved', return_value=saved):
                runtime.reinstall(1000, 'CUSTOM', images)
                read_image.assert_called_once_with(images / 'system.img')
                if new_text: self.assertEqual(overlay_init.read_text(), new_text)
                # The image then runs with its own script; Desktop shows as not installed.
                else: self.assertFalse(overlay_init.exists())


if __name__=="__main__":unittest.main()

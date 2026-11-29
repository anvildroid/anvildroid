"""Experimental NVIDIA native backend for GPUs Venus cannot serve.

Shiro836/waydroid-nvidia's default mode ("nvidia-prolapse"): Mesa NVK and an
open-source backend run inside Android and talk to the host's NVIDIA kernel
module through /dev/nvidia*. Its drivers, gralloc, composer and ANGLE are
modules of the project's own Android 13 vendor image, which this backend uses
unmodified in place of a device's vendor image. No NVIDIA userspace library and
no host renderer process are involved, and nothing on the host is changed.

GTX 900/10 (Maxwell, Pascal) and Titan V cannot run the open kernel module that
Venus needs, so they use this backend. Hardware video decode is not enabled:
the upstream decoder starts at Turing, where Venus remains the default.
"""
from pathlib import Path
import hashlib
import json
import os
import re
import stat
import subprocess
import threading
import urllib.parse
import urllib.request
import zipfile

UPSTREAM_REPO = 'Shiro836/waydroid-nvidia'
UPSTREAM_VERSION = 'v0.2.0'
# The release's Waydroid OTA zip (one member, vendor.img) and the image in it.
ARCHIVE = {
    'filename': f'waydroid-nvidia-vendor-x86_64-{UPSTREAM_VERSION}.zip',
    'url': f'https://github.com/{UPSTREAM_REPO}/releases/download/{UPSTREAM_VERSION}/'
           f'waydroid-nvidia-vendor-x86_64-{UPSTREAM_VERSION}.zip',
    'sha256': '692a0eeb45c288492f66ddba5b77ea15f00f88eca5354b048ec4b1e752aee29b',
    'bytes': 201705521,
}
IMAGE = {
    'sha256': '0df582f5941ed9e835f7cd2cf8fe3ecc199e27ce249692307ce86f87ae93357f',
    'bytes': 687030272,
}
# Identity the image carries in /vendor/build.prop.
IMAGE_PROPERTIES = {
    'ro.vendor.nvidia_prolapse.version': UPSTREAM_VERSION,
    'ro.vendor.nvidia_prolapse.build_record': 'ca6440a48fe57df6c4ca82b2195575877e1516bd4258d96d4ed45bd04b810132',
    'ro.vendor.build.version.sdk': '33',
}
# Lives beside downloaded Android images, so it follows the image cache when
# the user moves that off the system disk.
STORE = Path('/var/lib/anvildroid-controller/image-cache')
IMAGE_NAME = f'nvidia-native-{UPSTREAM_VERSION}-vendor.img'
RECORD_NAME = f'nvidia-native-{UPSTREAM_VERSION}.json'
# A root-owned file naming "native" or "venus" overrides the automatic choice
# (testing; see packaging/NVIDIA.md).
OVERRIDE = Path('/etc/anvildroid/nvidia-backend')
OWNER = 0  # the controller's uid; tests run unprivileged

# Upstream's tested range. The backend packs kernel requests for the exact
# release and refuses an unknown one itself; this bound only gives the reason
# before Android starts.
DRIVER_BRANCHES = (550, 615)
# PCI device IDs: Maxwell starts at GM108 (0x1340), Turing at TU102 (0x1e00).
# Everything between is Maxwell, Pascal or Volta, none of which the open
# kernel module supports.
LEGACY_DEVICE_IDS = (0x1340, 0x1e00)

MEDIA_SERVICE = 'android-hardware-media-c2-nvprolapse'
MEDIA_RC = 'odm/etc/init/android.hardware.media.c2@1.2-service-nvprolapse.rc'
MEDIA_VINTF = 'odm/etc/vintf/manifest/android.hardware.media.c2@1.2-nvprolapse.xml'
NO_DECODE_VINTF = ('<!-- AnvilDroid: hardware video decode is not enabled, so no Codec2 HAL is declared. -->\n'
                   '<manifest version="1.0" type="device">\n</manifest>\n')


def image_path(store=STORE):
    return store / IMAGE_NAME


def record_path(store=STORE):
    return store / RECORD_NAME


def driver(root=Path('/')):
    """(version tuple or None, open module?) of the loaded kernel module."""
    try:
        text = (root / 'proc/driver/nvidia/version').read_text()
    except OSError:
        return None, False
    match = re.search(r'Kernel Module(?: for \S+)?\s+(\d+)\.(\d+)(?:\.(\d+))?', text)
    version = tuple(int(part or 0) for part in match.groups()) if match else None
    return version, 'Open Kernel Module' in text


def legacy_gpu(device_id):
    """True for a GPU older than Turing that this backend drives."""
    try:
        value = int(device_id, 16)
    except (TypeError, ValueError):
        return False
    return LEGACY_DEVICE_IDS[0] <= value < LEGACY_DEVICE_IDS[1]


def override(path=OVERRIDE):
    try:
        info = path.lstat()
        if not stat.S_ISREG(info.st_mode) or info.st_uid != OWNER or info.st_mode & 0o022:
            return None
        value = path.read_text()[:32].strip()
    except OSError:
        return None
    return value if value in ('native', 'venus') else None


def selected(device_id, root=Path('/'), forced=None):
    """Whether an NVIDIA GPU uses this backend instead of Venus."""
    forced = forced if forced is not None else override()
    if forced:
        return forced == 'native'
    return legacy_gpu(device_id)


def device_nodes(dev=Path('/dev')):
    """Host nodes the in-guest driver opens. The kernel module registers only
    character regions, so nvidia-modprobe (not udev) creates missing files."""
    def present():
        return sorted(path for path in dev.glob('nvidia[0-9]*')
                      if re.fullmatch(r'nvidia\d+', path.name) and stat.S_ISCHR(path.stat().st_mode))
    fixed = [dev / 'nvidiactl', dev / 'nvidia-modeset']
    if dev == Path('/dev') and (not present() or not all(path.exists() for path in fixed)):
        try:
            subprocess.run(['nvidia-modprobe', '-c', '0', '-m'], capture_output=True, timeout=20)
        except (OSError, subprocess.SubprocessError):
            pass
    missing = [str(path) for path in fixed if not path.exists()]
    gpus = present()
    if missing or not gpus:
        raise RuntimeError('NVIDIA device nodes are missing (' + ', '.join(missing or [str(dev / 'nvidia0')])
                           + '); run nvidia-modprobe -c 0 -m on the host')
    return fixed + gpus


def installed(store=STORE):
    """The verified vendor image, or None. The hash is checked when the image
    is installed; later starts compare the recorded size and timestamp, which
    a move of the image cache preserves."""
    image, record = image_path(store), record_path(store)
    try:
        saved = json.loads(record.read_text())
        info = image.lstat()
        record_info = record.lstat()
    except (OSError, ValueError):
        return None
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != OWNER or info.st_mode & 0o077
            or not stat.S_ISREG(record_info.st_mode) or record_info.st_uid != OWNER or record_info.st_mode & 0o022
            or info.st_size != IMAGE['bytes'] or not isinstance(saved, dict)
            or saved.get('sha256') != IMAGE['sha256'] or saved.get('mtime_ns') != info.st_mtime_ns):
        return None
    return image


def file_sha256(path, cancel=None):
    digest = hashlib.sha256()
    with open(path, 'rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            if cancel is not None and cancel():
                raise RuntimeError('Cancelled')
            digest.update(block)
    return digest.hexdigest()


def install_image(source, store=STORE, cancel=None):
    """Verify an extracted vendor.img and put it in place atomically."""
    source = Path(source)
    if source.stat().st_size != IMAGE['bytes'] or file_sha256(source, cancel) != IMAGE['sha256']:
        raise RuntimeError('NVIDIA native vendor image does not match the pinned release')
    target = image_path(store)
    pending = target.with_name(target.name + '.new')
    try:
        os.link(source, pending)
        source.unlink()
    except OSError:
        with open(source, 'rb') as reader, open(pending, 'wb') as writer:
            for block in iter(lambda: reader.read(1024 * 1024), b''):
                writer.write(block)
            writer.flush()
            os.fsync(writer.fileno())
    os.chmod(pending, 0o600)
    os.replace(pending, target)
    info = target.lstat()
    record = record_path(store)
    temporary = record.with_name(record.name + '.new')
    temporary.write_text(json.dumps({'version': UPSTREAM_VERSION, 'sha256': IMAGE['sha256'],
                                     'mtime_ns': info.st_mtime_ns}))
    os.chmod(temporary, 0o600)
    os.replace(temporary, record)
    return target


def remove_image(store=STORE):
    for path in (record_path(store), image_path(store)):
        path.unlink(missing_ok=True)


DOWNLOAD_HOSTS = ('github.com', 'objects.githubusercontent.com', 'release-assets.githubusercontent.com')
PART_PREFIX = '.nvidia-native-'


def trusted_url(url):
    parsed = urllib.parse.urlsplit(url)
    if (parsed.scheme != 'https' or parsed.username or parsed.password or parsed.port not in (None, 443)
            or parsed.hostname not in DOWNLOAD_HOSTS):
        raise RuntimeError('NVIDIA driver download redirected outside the trusted GitHub hosts')
    return url


class _Redirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, message, headers, url):
        return super().redirect_request(request, fp, code, message, headers, trusted_url(url))


def fetch_archive(destination, cancel, progress, opener=None):
    """Download the pinned release archive; the caller verifies nothing else."""
    opener = opener or urllib.request.build_opener(urllib.request.ProxyHandler({}), _Redirect())
    request = urllib.request.Request(trusted_url(ARCHIVE['url']), headers={'User-Agent': 'AnvilDroid'})
    digest, received = hashlib.sha256(), 0
    with opener.open(request, timeout=30) as response, open(destination, 'wb') as stream:
        os.chmod(destination, 0o600)
        while True:
            if cancel(): raise RuntimeError('Cancelled')
            block = response.read1(min(1024 * 1024, ARCHIVE['bytes'] - received + 1))
            if not block: break
            received += len(block)
            if received > ARCHIVE['bytes']:
                raise RuntimeError('NVIDIA driver download exceeded the expected size')
            digest.update(block)
            stream.write(block)
            progress(received)
        stream.flush()
        os.fsync(stream.fileno())
    if received != ARCHIVE['bytes']:
        raise RuntimeError('NVIDIA driver download was interrupted; try again')
    if digest.hexdigest() != ARCHIVE['sha256']:
        raise RuntimeError('NVIDIA driver download does not match the pinned release')


def extract_image(archive, destination, cancel):
    with zipfile.ZipFile(archive) as bundle:
        members = bundle.infolist()
        if len(members) != 1 or members[0].filename != 'vendor.img' or members[0].file_size != IMAGE['bytes']:
            raise RuntimeError('Unexpected NVIDIA driver archive contents')
        written = 0
        with bundle.open(members[0]) as reader, open(destination, 'wb') as writer:
            os.chmod(destination, 0o600)
            for block in iter(lambda: reader.read(1024 * 1024), b''):
                if cancel(): raise RuntimeError('Cancelled')
                written += len(block)
                if written > IMAGE['bytes']:
                    raise RuntimeError('Unexpected NVIDIA driver archive contents')
                writer.write(block)
            writer.flush()
            os.fsync(writer.fileno())


class Installer:
    """One background download of the driver image, shared by all users: the
    image is a pinned public file, not anyone's data."""
    def __init__(self, store=STORE, fetch=fetch_archive):
        self.store, self.fetch = Path(store), fetch
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.thread = None
        self.state = {'status': 'Idle', 'received_bytes': 0, 'error': None}
        self.clean()

    def clean(self):
        try:
            for path in self.store.glob(PART_PREFIX + '*.part'):
                path.unlink(missing_ok=True)
        except OSError:
            pass

    def active(self):
        return self.thread is not None and self.thread.is_alive()

    def status(self):
        with self.lock:
            return {'version': UPSTREAM_VERSION, 'installed': installed(self.store) is not None,
                    'download_bytes': ARCHIVE['bytes'], 'image_bytes': IMAGE['bytes'], **self.state}

    def start(self):
        with self.lock:
            if self.active():
                raise RuntimeError('The NVIDIA driver image is already being downloaded')
            if installed(self.store) is None:
                space = os.statvfs(self.store)
                if space.f_bavail * space.f_frsize < ARCHIVE['bytes'] + IMAGE['bytes'] + 64 * 1024 * 1024:
                    raise RuntimeError('Not enough free space for the NVIDIA driver image (about 900 MB needed)')
                self.stop.clear()
                self.state = {'status': 'Downloading', 'received_bytes': 0, 'error': None}
                self.thread = threading.Thread(target=self.run, name='nvidia-native-image', daemon=True)
                self.thread.start()
        return self.status()

    def update(self, **fields):
        with self.lock:
            self.state.update(fields)

    def run(self):
        archive = self.store / (PART_PREFIX + 'archive.part')
        image = self.store / (PART_PREFIX + 'vendor.part')
        error = None
        try:
            self.fetch(archive, self.stop.is_set, lambda received: self.update(received_bytes=received))
            self.update(status='Installing')
            extract_image(archive, image, self.stop.is_set)
            archive.unlink()
            install_image(image, self.store, self.stop.is_set)
        except Exception as failure:  # reported to the user; nothing is left half-installed
            error = 'Cancelled' if self.stop.is_set() else (str(failure) or type(failure).__name__)[-400:]
        finally:
            for path in (archive, image):
                path.unlink(missing_ok=True)
        self.update(status='Cancelled' if error == 'Cancelled' else 'Failed' if error else 'Idle',
                    error=None if error == 'Cancelled' else error)

    def cancel(self):
        self.stop.set()
        return self.status()

    def remove(self):
        with self.lock:
            if self.active():
                raise RuntimeError('Wait for the NVIDIA driver image download to finish')
            remove_image(self.store)
            self.state = {'status': 'Idle', 'received_bytes': 0, 'error': None}
        return self.status()

    def close(self):
        self.stop.set()
        thread = self.thread
        if thread is not None:
            thread.join(timeout=30)


def preflight(root=Path('/'), store=None):
    version, open_module = driver(root)
    modeset = ''
    try:
        modeset = (root / 'sys/module/nvidia_drm/parameters/modeset').read_text().strip()
    except OSError:
        pass
    store = store if store is not None else (STORE if root == Path('/') else root / str(STORE).lstrip('/'))
    low, high = DRIVER_BRANCHES
    image = installed(store)
    checks = [
        {'id': 'kernel_module', 'status': 'ok' if version else 'blocked',
         'detail': ('NVIDIA ' + ('open' if open_module else 'closed') + ' kernel module detected.'
                    if version else 'NVIDIA kernel module is unavailable.')},
        {'id': 'driver', 'status': 'ok' if version and low <= version[0] <= high else 'blocked',
         'detail': f'The native NVIDIA driver supports host driver {low} to {high}.'},
        {'id': 'modeset', 'status': 'ok' if modeset in ('Y', '1') else 'blocked' if modeset in ('N', '0') else 'unknown',
         'detail': 'Requires nvidia-drm.modeset=1; unreadable state must be checked by the privileged controller.'},
        {'id': 'image', 'status': 'ok' if image else 'missing',
         'detail': ('NVIDIA driver image ' + UPSTREAM_VERSION + ' is installed.' if image else
                    'NVIDIA driver image is not downloaded yet.')},
    ]
    blocked = next((check['detail'] for check in checks if check['status'] == 'blocked'), None)
    return {'backend': 'nvidia-native', 'implemented': True, 'experimental': True,
            'upstream_repo': UPSTREAM_REPO, 'upstream_version': UPSTREAM_VERSION,
            'driver_version': '.'.join(map(str, version)) if version else None,
            'open_module': open_module, 'checks': checks,
            'image': {'installed': bool(image), 'download_bytes': ARCHIVE['bytes'], 'image_bytes': IMAGE['bytes']},
            'detail': 'Experimental native NVIDIA driver for GTX 900/10 series, Android 13 only, '
                      'without hardware video decode. ' + (blocked or checks[-1]['detail'])}


def ready(report):
    return bool(report and all(check['status'] == 'ok' for check in report['checks']))


def prerequisites_ready(report):
    """Everything except the downloadable image."""
    return bool(report and all(check['status'] == 'ok' for check in report['checks'] if check['id'] != 'image'))


def check_system(root):
    """The upstream vendor image is built for Waydroid's LineageOS 20 only."""
    build = (root / 'system/build.prop').read_text()
    match = re.search(r'^ro.build.version.sdk=(\d+)\s*$', build, re.M)
    if not match or match[1] != '33':
        raise RuntimeError('The native NVIDIA driver supports Android 13 (LineageOS 20) images only. '
                           'Create the device from an Android 13 image, or select Software rendering.')
    display = root / 'system/bin/surfaceflinger'
    if b'vendor.waydroid.display@1.0' not in display.read_bytes():
        raise RuntimeError('Image lacks the Waydroid display ABI required by the native NVIDIA driver')


def check_vendor(vendor):
    """The mounted vendor tree must be the pinned image, not a look-alike."""
    values = {}
    for line in (vendor / 'build.prop').read_text(errors='replace').splitlines():
        key, separator, value = line.partition('=')
        if separator and not key.lstrip().startswith('#'):
            values[key.strip()] = value.strip()
    for key, expected in IMAGE_PROPERTIES.items():
        if values.get(key) != expected:
            raise RuntimeError('NVIDIA driver image identity mismatch: ' + key)
    for relative in ('lib64/hw/vulkan.nvidia.so', 'lib/hw/vulkan.nvidia.so', 'lib64/egl/libEGL_angle.so',
                     'lib64/hw/hwcomposer.waydroid.so', 'lib64/hw/gralloc.minigbm_gbm_mesa.so', MEDIA_RC, MEDIA_VINTF):
        if not (vendor / relative).is_file():
            raise RuntimeError('NVIDIA driver image is incomplete: ' + relative)


def no_decode_files(vendor, directory):
    """Run the image's Codec2 NVDEC service once and declare no Codec2 HAL, as
    upstream does on a GPU without a supported decoder; Android then lists its
    software decoders. Returns [(source, target relative to /vendor)]."""
    text = (vendor / MEDIA_RC).read_text()
    lines = text.splitlines()
    sections = [line for line in lines if line and not line[0].isspace() and not line.startswith('#')]
    if len(sections) != 1 or sections[0].split()[:2] != ['service', MEDIA_SERVICE]:
        raise RuntimeError('Unsupported Codec2 service definition in the NVIDIA driver image')
    if not any(line.split() == ['oneshot'] for line in lines):
        text = text.rstrip('\n') + '\n    oneshot\n'
    directory.mkdir(mode=0o755, exist_ok=True)
    directory.chmod(0o755)
    result = []
    for name, content, target in (('no-decode.rc', text, MEDIA_RC), ('no-decode-vintf.xml', NO_DECODE_VINTF, MEDIA_VINTF)):
        path = directory / name
        path.write_text(content)
        path.chmod(0o644)
        result.append((path, target))
    return result


PROPERTY_KEYS = (
    'mesa.vn.debug', 'mesa.vtest.socket.name', 'debug.renderengine.backend',
    'debug.angle.feature_overrides_disabled', 'gralloc.gbm.device',
    'ro.hardware.egl', 'ro.hardware.gralloc', 'ro.hardware.vulkan',
    'ro.waydroid.software_rendering', 'ro.waydroid.override_props', 'debug.hwui.renderer',
    'ro.zygote.disable_gl_preload', 'debug.stagefright.ccodec',
    'debug.stagefright.omx_default_rank.sw-audio', 'debug.stagefright.omx_default_rank.sw-other')


def properties(props, node):
    overrides = {
        'ro.hardware.vulkan': 'nvidia', 'ro.hardware.egl': 'angle',
        'ro.hardware.gralloc': 'minigbm_gbm_mesa', 'gralloc.gbm.device': node,
        # The zygote would keep /dev/nvidia* open and system_server aborts at fork.
        'ro.zygote.disable_gl_preload': 'true',
        'ro.waydroid.software_rendering': '0', 'ro.waydroid.override_props': 'false',
        # Upstream's media ranks for its vendor image (Codec2 first, OMX software behind it).
        'debug.stagefright.ccodec': '4',
        'debug.stagefright.omx_default_rank.sw-audio': '4',
        'debug.stagefright.omx_default_rank.sw-other': '256',
    }
    keys = tuple(key + '=' for key in PROPERTY_KEYS)
    return [p for p in props if not p.startswith(keys)] + [key + '=' + value for key, value in overrides.items()]

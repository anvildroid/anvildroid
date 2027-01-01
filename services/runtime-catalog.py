"""Read-only image sources: official OTA discovery and the project's community list.
Never downloads or activates Android images."""
import copy
import json
import os
import platform
import re
import stat
import tempfile
import threading
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor

BASE = 'https://ota.waydro.id/'
CHANNELS = {
    'VANILLA': 'system/lineage/waydroid_x86_64/VANILLA.json',
    'GAPPS': 'system/lineage/waydroid_x86_64/GAPPS.json',
    'MAINLINE': 'vendor/waydroid_x86_64/MAINLINE.json',
}
MAX_METADATA = 2 * 1024 * 1024

# Community builds are not published through the official OTA channels. The
# project keeps a list of the ones it tested, each pinned by size and SHA-256
# and marked with the first AnvilDroid version that runs it. They download as
# named custom images and never replace an official flavor.
COMMUNITY_URL = 'https://raw.githubusercontent.com/anvildroid/anvildroid/main/catalog/images.json'
COMMUNITY_SCHEMA = 1
# Must equal the workspace version in Cargo.toml (tests/test_runtime_catalog.py checks).
VERSION = '0.2.4-rc.2'
RELEASE_FILE = re.compile(r'https://github\.com/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/releases/download/[A-Za-z0-9_.-]+/([A-Za-z0-9_.+-]+\.zip)')


def version_key(text):
    # A pre-release of X.Y.Z offers what X.Y.Z offers: its own version is
    # compared without the suffix.
    if isinstance(text, str): text = re.sub(r'-(?:alpha|beta|rc)\.\d{1,4}$', '', text)
    if not isinstance(text, str) or not re.fullmatch(r'\d{1,4}(\.\d{1,4}){1,3}', text):
        raise RuntimeError('Invalid version in the community image list')
    return tuple(int(part) for part in text.split('.'))


def community_images(payload, version=VERSION):
    """Validated entries of the project's community image list. An entry made
    for a newer AnvilDroid stays listed, marked as needing an update."""
    if not isinstance(payload, dict) or type(payload.get('schema')) is not int:
        raise RuntimeError('Invalid community image list')
    if payload['schema'] > COMMUNITY_SCHEMA:
        raise RuntimeError('The community image list needs a newer AnvilDroid; update the app')
    rows = payload.get('images')
    if payload['schema'] < 1 or not isinstance(rows, list) or len(rows) > 64:
        raise RuntimeError('Invalid community image list')
    entries, current = [], version_key(version)
    for row in rows:
        if not isinstance(row, dict): raise RuntimeError('Invalid community image entry')
        identifier, name, publisher, android = (row.get(key) for key in ('id', 'name', 'publisher', 'android'))
        if (not isinstance(identifier, str) or not re.fullmatch(r'[a-z0-9][a-z0-9.-]{2,63}', identifier)
                or any(item['id'] == identifier for item in entries)
                or not all(isinstance(text, str) and 0 < len(text) <= 80 and text.isprintable() for text in (name, publisher))
                or not isinstance(android, str) or not re.fullmatch(r'\d{1,2}', android)
                or type(row.get('google')) is not bool):
            raise RuntimeError('Invalid community image entry')
        files = {}
        for kind in ('system', 'vendor'):
            item = row.get(kind)
            if not isinstance(item, dict): raise RuntimeError('Invalid community image entry')
            url, filename = item.get('url'), item.get('filename')
            match = RELEASE_FILE.fullmatch(url) if isinstance(url, str) and len(url) <= 512 else None
            if (match is None or match.group(1) != filename
                    or not isinstance(item.get('sha256'), str) or not re.fullmatch(r'[0-9a-f]{64}', item['sha256'])
                    or type(item.get('bytes')) is not int or not 0 < item['bytes'] <= 8 * 1024**3):
                raise RuntimeError('Community image source, checksum or metadata is invalid')
            files[kind] = {'filename': filename, 'sha256': item['sha256'], 'bytes': item['bytes'], 'url': url}
        minimum = row.get('min_version')
        entries.append({'id': identifier, 'name': name, 'publisher': publisher, 'android': android,
                        'google': row['google'], 'min_version': minimum,
                        'compatible': version_key(minimum) <= current,
                        'download_bytes': files['system']['bytes'] + files['vendor']['bytes'], **files})
    return entries


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, message, headers, url):
        raise RuntimeError('Official OTA metadata unexpectedly redirected; check again later')


def fetch(channel):
    # No caller-selected URLs, proxies, redirects or unbounded metadata bodies.
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
    with opener.open(COMMUNITY_URL if channel == 'COMMUNITY' else BASE + CHANNELS[channel], timeout=10) as response:
        data = response.read(MAX_METADATA + 1)
    if len(data) > MAX_METADATA:
        raise RuntimeError('OTA metadata exceeds the size limit')
    return json.loads(data)


def latest(payload, channel):
    rows = payload.get('response') if isinstance(payload, dict) else None
    if not isinstance(rows, list) or not rows or len(rows) > 10000:
        raise RuntimeError('Invalid or empty OTA image catalog')
    kind = 'vendor' if channel == 'MAINLINE' else 'system'
    directory = 'vendor/waydroid_x86_64' if kind == 'vendor' else 'system/lineage/waydroid_x86_64'
    entries = []
    for row in rows:
        if not isinstance(row, dict):
            raise RuntimeError('Invalid OTA image entry')
        filename, version = row.get('filename'), row.get('version')
        if (not isinstance(filename, str) or not isinstance(version, str)
                or not re.fullmatch(r'\d+\.\d+', version)
                or not re.fullmatch(r'lineage-' + re.escape(version) + r'-\d{8}-' + channel + r'-waydroid_x86_64-' + kind + r'\.zip', filename)
                or row.get('romtype') != channel
                or type(row.get('datetime')) is not int or row['datetime'] <= 0
                or type(row.get('size')) is not int or not 0 < row['size'] <= 8 * 1024**3
                or not isinstance(row.get('id'), str) or not re.fullmatch(r'[0-9a-f]{64}', row['id'])
                or row.get('url') != f'https://sourceforge.net/projects/waydroid/files/images/{directory}/{filename}/download'):
            raise RuntimeError('OTA image source, checksum or metadata is invalid')
        entries.append({'filename': filename, 'version': version, 'sha256': row['id'],
                        'bytes': row['size'], 'published_at': row['datetime'], 'url': row['url']})
    return max(entries, key=lambda entry: entry['published_at'])


def discover():
    if platform.machine() != 'x86_64':
        raise RuntimeError('Image discovery currently supports x86_64 only')
    with ThreadPoolExecutor(max_workers=4) as pool:
        tasks = {channel: pool.submit(fetch, channel) for channel in CHANNELS}
        listed = pool.submit(fetch, 'COMMUNITY')
        images = {channel: latest(task.result(), channel) for channel, task in tasks.items()}
        # The official images stay available when the community list does not load.
        try: community, community_error = community_images(listed.result()), None
        except Exception as failure: community, community_error = [], str(failure)[-256:]
    vendor = images['MAINLINE']
    return {'checked_at': int(time.time()), 'architecture': 'x86_64', 'source': BASE,
            'version': VERSION, 'community': community, 'community_error': community_error,
            'variants': [{'flavor': flavor, 'system': images[flavor], 'vendor': vendor,
                          'download_bytes': images[flavor]['bytes'] + vendor['bytes'],
                          'matching_versions': images[flavor]['version'] == vendor['version']}
                         for flavor in ('VANILLA', 'GAPPS')]}


def saved_report(path):
    """The stored report, or None when there is none or it cannot be trusted.
    Compatibility is decided again: the app may have been updated since."""
    if path is None: return None
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
        with os.fdopen(fd) as stream:
            info = os.fstat(stream.fileno())
            if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.geteuid() or info.st_mode & 0o077
                    or info.st_nlink != 1 or info.st_size > MAX_METADATA):
                return None
            report = json.load(stream)
        if (not isinstance(report, dict) or type(report.get('checked_at')) is not int
                or not isinstance(report.get('variants'), list) or not isinstance(report.get('community'), list)
                or not all(isinstance(item, dict) and isinstance(item.get(key), str)
                           and all(isinstance(item.get(kind), dict) for kind in ('system', 'vendor'))
                           for key, items in (('flavor', report['variants']), ('id', report['community']))
                           for item in items)):
            return None
        for item in report['community']:
            item['compatible'] = version_key(item.get('min_version')) <= version_key(VERSION)
        report['version'] = VERSION
        return report
    except (OSError, ValueError, RuntimeError):
        return None


def save_report(path, report):
    if path is None: return
    fd, temporary = tempfile.mkstemp(prefix='.image-catalog-', dir=path.parent)
    try:
        with os.fdopen(fd, 'w') as stream:
            json.dump(report, stream)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        try: os.unlink(temporary)
        except FileNotFoundError: pass


class Catalog:
    """One bounded background check; status requests do not access the network."""
    def __init__(self, path=None):
        self.lock = threading.Lock()
        self.path = path
        # The last successful check is kept on disk and shown as a previous
        # result (status Idle); a download still needs a current check.
        self.state = {'status': 'Idle', 'report': saved_report(path), 'error': None}
        self.last_attempt = None

    def request(self, refresh):
        if type(refresh) is not bool:
            raise RuntimeError('refresh must be a boolean')
        with self.lock:
            now = time.monotonic()
            if refresh and self.state['status'] != 'Checking':
                if self.last_attempt is not None and now - self.last_attempt < 30:
                    raise RuntimeError('Wait 30 seconds between image source checks')
                self.last_attempt = now
                self.state.update(status='Checking', error=None)
                threading.Thread(target=self.check, name='image-catalog', daemon=True).start()
            return copy.deepcopy(self.state)

    def check(self):
        try:
            report, error = discover(), None
        except Exception as failure:
            report, error = None, str(failure)[-512:]
        with self.lock:
            # Preserve the last successful report, explicitly marked stale by status.
            if report is not None:
                self.state['report'] = report
                try: save_report(self.path, report)
                except OSError: pass  # only the next start loses the list
            self.state.update(status='Failed' if error else 'Ready', error=error)

    def selection(self, flavor, system_sha256, vendor_sha256):
        with self.lock:
            if self.state['status'] != 'Ready' or time.time() - self.state['report']['checked_at'] > 3600:
                raise RuntimeError('Check official images again before downloading')
            pinned = next((item for item in self.state['report'].get('community', ()) if item['id'] == flavor), None)
            if pinned is not None:
                if not pinned['compatible']:
                    raise RuntimeError(f"This image needs AnvilDroid {pinned['min_version']} or newer; update the app")
                if pinned['system']['sha256'] != system_sha256 or pinned['vendor']['sha256'] != vendor_sha256:
                    raise RuntimeError('Selected community image changed; check images again')
                # Kept apart from the official flavors in the image library.
                return dict(copy.deepcopy(pinned), flavor='CUSTOM',
                            custom_name=f"{pinned['name']} ({pinned['publisher']})")
            variant = next((item for item in self.state['report']['variants'] if item['flavor'] == flavor), None)
            if (variant is None or not variant['matching_versions']
                    or variant['system']['sha256'] != system_sha256 or variant['vendor']['sha256'] != vendor_sha256):
                raise RuntimeError('Selected images changed or are incompatible; check official images again')
            return copy.deepcopy(variant)

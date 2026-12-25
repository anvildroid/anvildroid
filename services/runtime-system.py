"""Waydroid system-service integration; hooks live only in this process.

The distribution's Waydroid modules and Android images remain untouched.
Guest NVIDIA libraries are read-only bind mounts for one container session.
"""
import atexit
import ctypes
import gc
import importlib.util
import json
import logging
import os
from pathlib import Path
import re
import stat
import subprocess
import threading
import sys
import tempfile
import time
import types


BASE = Path(__file__).resolve().parent
STATE = Path('/run/anvildroid-system')
MARKER = STATE / 'integration.json'
DROPIN = Path('/usr/lib/systemd/system/waydroid-container.service.d/50-anvildroid.conf')
LOG = Path('/var/lib/waydroid/anvildroid-nvidia-renderer.log')
# Freezing normally takes well under a second. A task in uninterruptible disk
# I/O cannot be frozen at all, however long Waydroid waits.
FREEZE_TIMEOUT = 15


def module(name):
    spec = importlib.util.spec_from_file_location(name.replace('-', '_'), BASE / (name + '.py'))
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


gpu = module('runtime-gpu')
existing = module('runtime-existing')
workarea = module('runtime-workarea')
default_shares = module('runtime-default-shares')


def configured_binder_nodes(tools, args):
    cfg = tools.config.load(args)['waydroid']
    names = [cfg.get(key) for key in ('binder', 'vndbinder', 'hwbinder')]
    if not any(names):
        return []  # The service can run before first initialization.
    if any(not isinstance(name, str) or not re.fullmatch(r'[A-Za-z0-9_-]{1,255}', name)
           or name == 'binder-control' for name in names) or len(set(names)) != 3:
        raise RuntimeError('Invalid configured Default Binder device names')
    return names


def prepare_host_binder(tools, args, dev=Path('/dev')):
    """Prepare the shared stock Binder context before mount isolation.

    Invoke the distribution's allocation API, without copying its driver code.
    Never run its probe here: that probe may mount a new binderfs over an
    existing context when only one configured node is missing.
    """
    names = configured_binder_nodes(tools, args)
    def character(path):
        try: return stat.S_ISCHR(path.stat().st_mode)
        except FileNotFoundError: return False
    if not names:
        # First initialization selects devices before saving their names.
        # Prepare its supported defaults in the host namespace now, so that
        # the later D-Bus initializer does not create a private Binder context.
        cfg = tools.config.load(args)['waydroid']
        drivers = tools.helpers.drivers
        names = []
        for group in (drivers.BINDER_DRIVERS, drivers.VNDBINDER_DRIVERS, drivers.HWBINDER_DRIVERS):
            candidates = group if cfg.get('vendor_type', 'MAINLINE') == 'MAINLINE' else group[:-1]
            if not candidates: raise RuntimeError('Stock Waydroid has no supported Binder devices')
            # Stock initialization selects the last existing supported device.
            present = [name for name in candidates if character(dev / name)]
            names.append(present[-1] if present else candidates[0])
        if any(not re.fullmatch(r'[A-Za-z0-9_-]{1,255}', name) or name == 'binder-control'
               for name in names) or len(set(names)) != 3:
            raise RuntimeError('Invalid stock Default Binder device names')
    missing = [name for name in names if not character(dev / name)]
    if not missing: return
    for name in missing:
        target = dev / name
        if target.exists() or target.is_symlink():
            # The stock dangling alias is safe only at the exact fixed source.
            if not target.is_symlink() or os.readlink(target) != str(dev / 'binderfs' / name):
                raise RuntimeError('Refusing to replace existing Default Binder path: ' + str(target))
    # An empty rcfile lets LXC positively report STOPPED before the first
    # container config exists; its control identity still uses this path/name.
    # Do not interpret a failed query as STOPPED.
    status = existing.linux.run_bounded('lxc-info', '--rcfile=/dev/null', '-P', tools.config.defaults['lxc'],
        '-n', 'waydroid', '-sH', timeout=3, full_output=True, output_limit=256,
        operation='Default Binder context safety check').strip()
    if status != 'STOPPED':
        raise RuntimeError('Stop Default before preparing missing host Binder devices')
    binderfs = dev / 'binderfs'
    mounted = None
    with open('/proc/self/mountinfo') as stream:
        for line in stream:
            fields = line.split()
            if fields[4] == str(binderfs): mounted = fields[fields.index('-') + 1]
    if mounted is not None and mounted != 'binder':
        raise RuntimeError('Default Binder directory has an unrelated mount')
    if mounted is None:
        if binderfs.is_symlink() or binderfs.exists() and any(binderfs.iterdir()):
            raise RuntimeError('Default Binder directory must be empty before mounting')
        # Built-in Binder (NixOS and other kernels with =y) has no module.
        with open('/proc/filesystems') as stream:
            builtin = any(line.split()[-1:] == ['binder'] for line in stream)
        if not builtin:
            existing.linux.run_bounded('modprobe', 'binder_linux', timeout=10,
                                      operation='Default Binder module preparation')
        binderfs.mkdir(mode=0o755, exist_ok=True)
        existing.linux.run_bounded('mount', '-t', 'binder', 'binder', binderfs, timeout=5,
                                  operation='Default host Binder filesystem')
    allocate = []
    for name in missing:
        source = binderfs / name
        if not character(source):
            if source.exists() or source.is_symlink():
                raise RuntimeError('Invalid existing Default Binder source: ' + str(source))
            allocate.append(name)
    if allocate: tools.helpers.drivers.allocBinderNodes(args, allocate)
    for name in missing:
        source, target = binderfs / name, dev / name
        if not character(source): raise RuntimeError('Default Binder allocation did not create ' + name)
        if not target.is_symlink(): target.symlink_to(source)
    if not all(character(dev / name) for name in names):
        raise RuntimeError('Default host Binder devices are unavailable')


def host_binder_child():
    if os.geteuid() != 0: raise RuntimeError('Default Binder preparation requires root')
    launcher = Path('/usr/bin/waydroid').resolve(strict=True)
    sys.path.insert(0, str(launcher.parent))
    import tools
    args = types.SimpleNamespace()
    tools.prep_args(args)
    prepare_host_binder(tools, args)


def available():
    return gpu.nvidia.system_integration_available()


def prepare_native_thread_pool():
    """Create GLib's shared pool spawner in the private service baseline.

    libgbinder creates a nonexclusive pool on first hardware-service use.
    GLib's process-wide spawner and its later workers otherwise inherit that
    Android session's mounts and prevent verified teardown after stock Stop.
    This empty pool runs no task or Binder callback. Keep the normal holder
    guard: different GLib implementations must still fail closed on teardown.
    """
    glib = ctypes.CDLL('libglib-2.0.so.0')
    function = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_void_p)
    callback = function(lambda _data, _user_data: None)
    glib.g_thread_pool_new.argtypes = [function, ctypes.c_void_p, ctypes.c_int,
                                      ctypes.c_int, ctypes.POINTER(ctypes.c_void_p)]
    glib.g_thread_pool_new.restype = ctypes.c_void_p
    glib.g_thread_pool_free.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    glib.g_thread_pool_free.restype = None
    glib.g_error_free.argtypes = [ctypes.c_void_p]
    glib.g_error_free.restype = None
    error = ctypes.c_void_p()
    pool = glib.g_thread_pool_new(callback, None, 1, False, ctypes.byref(error))
    try:
        if error.value or not pool:
            raise RuntimeError('Cannot initialize the Default native thread pool before starting a session')
    finally:
        if pool: glib.g_thread_pool_free(pool, True, True)
        if error.value: glib.g_error_free(error)


class Integration:
    def __init__(self, tools, glib, original_mnt=None):
        self.tools, self.glib = tools, glib
        self.renderer = self.log = None
        self.timer = None
        self.args = None
        self.nvidia = False
        self.dri = None
        self.dri_node = None
        self.snapshots_disabled = False
        self.ime_deadline = None
        self.stopping = False
        self.stop_timer = None
        self.session_token = None
        self.package_hold = existing.linux.PackageHold()
        self.original_mnt = original_mnt
        self.sharing = (default_shares.SessionMounts(
            Path('/var/lib/anvildroid-controller'),
            existing.ExistingRuntime(Path('/var/lib/anvildroid-controller')), STATE, original_mnt, self.publish)
            if original_mnt is not None else None)
        self.original_start = tools.actions.container_manager.do_start
        self.original_stop = tools.actions.container_manager.stop
        self.original_mount = tools.helpers.images.mount_rootfs
        self.original_props = tools.helpers.images.make_prop

    def publish(self):
        if self.original_mnt is None: return
        default_shares.storage.atomic(MARKER, {
            'pid': os.getpid(), 'version': 2, 'sharing_version': 1,
            'start_time': default_shares.process_start(os.getpid()),
            'mount_namespace': os.readlink('/proc/self/ns/mnt'),
            'original_mount_namespace': self.original_mnt})

    def install(self):
        self.tools.actions.container_manager.do_start = self.start
        self.tools.actions.container_manager.freeze = self.freeze
        self.tools.actions.container_manager.stop = self.stop
        self.tools.helpers.images.mount_rootfs = self.mount
        self.tools.helpers.images.make_prop = self.props
        self.install_hardware_callbacks()
        self.install_stop_manager()

    def install_hardware_callbacks(self):
        hardware = self.tools.services.hardware_manager.IHardware
        original = hardware.add_service

        # Waydroid adds callbacks over time (1.6.3: shutdownRequest). Gate every
        # one of them instead of pinning a positional signature.
        def add_service(args, *callbacks):
            token = self.session_token

            def gate(callback):
                def invoke(*values, **keywords):
                    # Deferred Binder transactions may run after stock Stop
                    # joins its Python helper. They must not restart Android
                    # or replace images while cleanup yields to GLib, nor act
                    # on a later session.
                    if token is None or token is not self.session_token or self.stopping:
                        return 0
                    return callback(*values, **keywords)
                return invoke

            return original(args, *(gate(callback) if callable(callback) else callback
                                    for callback in callbacks))

        hardware.add_service = add_service

    def install_stop_manager(self):
        import dbus.service
        integration = self

        class ContainerManager(self.tools.actions.container_manager.DbusContainerManager):
            @dbus.service.method('id.waydro.ContainerManager', in_signature='b', out_signature='',
                                 async_callbacks=('reply', 'error'))
            def Stop(self, quit_session, reply, error):
                integration.stop_async(self.args, quit_session, reply, error)

        self.tools.actions.container_manager.DbusContainerManager = ContainerManager

    def start(self, args, session):
        if self.stopping:
            raise RuntimeError('Default is still stopping; wait for shared-folder cleanup')
        # Do not tear down an already-running session on a duplicate Start.
        if 'session' in args: return self.original_start(args, session)
        if self.sharing and self.sharing.active:
            raise RuntimeError('Default sharing cleanup is incomplete; retry Stop before starting')
        self.args = args
        try:
            if sync_user_runtime(session.get('user_id', '')):
                logging.info('Attached the desktop session folder of user %s', session.get('user_id'))
        except (OSError, RuntimeError) as error:
            # Starting then fails with LXC's own message about the missing socket.
            logging.warning('Desktop session folder is not visible to System Waydroid: %s', error)
        cfg = self.tools.config.load(args)
        for name in configured_binder_nodes(self.tools, args):
            try: ready = stat.S_ISCHR((Path('/dev') / name).stat().st_mode)
            except FileNotFoundError: ready = False
            if not ready:
                raise RuntimeError('Restart the Default container service to prepare host Binder devices')
        node = cfg['waydroid'].get('drm_device', 'auto')
        self.nvidia = gpu.is_nvidia(node)
        if self.sharing and self.tools.helpers.lxc.status(args) != 'STOPPED':
            raise RuntimeError('Stop the existing Default container before creating a private sharing session')
        try:
            self.session_token = object()
            # Updating the installed GUI alone used to leave Default's bridge
            # stale, causing its CSD plus KDE's SSD to appear together.
            # The system D-Bus service outlives container restarts and package
            # upgrades. Refresh the adapter before preparing each new boot.
            global existing
            existing = module('runtime-existing')
            runtime = existing.ExistingRuntime(Path('/var/lib/anvildroid-controller'))
            if self.sharing:
                self.sharing.runtime = runtime
                self.sharing.begin(session)
            runtime.sync_desktop_assets(int(session['user_id']))
            try: runtime.block_data_trim()
            except (OSError, RuntimeError) as error:
                # Android still boots; only its trim may stall a later stop.
                logging.warning('Default /data trim is not blocked: %s', error)
            # Select the host keyboard after boot; give up quietly if Android
            # never registers it (an image whose PackageManager skips it).
            self.ime_deadline = time.monotonic() + 300 if runtime.desktop_overlay() else None
            if self.nvidia:
                gpu.choose(node)
                if gpu.is_nvidia_native(node):
                    raise RuntimeError('This NVIDIA GPU needs the native NVIDIA driver, which System Waydroid cannot use')
                self.dri_node = node
                gpu.nvidia.trusted_payload()
                # The native X11 adapter also provides a private endpoint;
                # Venus itself only needs the user's NVIDIA Vulkan device.
                uid = int(session['user_id'])
                self.log = LOG.open('ab')
                self.renderer = gpu.nvidia.Renderer(directory=STATE / 'venus', private_host_endpoint=True)
                self.renderer.start(uid, self.log)
            else:
                # Android's ueventd recreates every DRM node sysfs shows, even
                # though LXC binds only the selected one. Apps then draw with
                # the first GPU into buffers of the selected one: their windows
                # show noise. Seen with Android 16 and 17 images on a host
                # with an Intel and an AMD GPU. Whatever GPU this session
                # gets is the only one Android can open.
                self.dri_node = self.session_render_node(args)
            self.original_start(args, session)
            if self.sharing:
                pid = existing.linux.run_bounded('lxc-info', '-P', Path(self.tools.config.defaults['lxc']),
                    '-n', 'waydroid', '-pH', timeout=2, full_output=True, output_limit=256,
                    operation='Default sharing container identity').strip()
                if not re.fullmatch(r'[1-9][0-9]*', pid): raise RuntimeError('Default Android process identity is unavailable')
                self.sharing.started(int(pid))
            if self.renderer or self.sharing or self.ime_deadline:
                self.timer = self.glib.timeout_add(1000, self.watch)
        except Exception:
            self.session_token = None
            try: self.original_stop(args)
            finally: self.close()
            raise

    def props(self, args, session, path):
        self.original_props(args, session, path)
        target = Path(path)
        props = target.read_text().splitlines()
        runtime = existing.ExistingRuntime(Path('/var/lib/anvildroid-controller'))
        if runtime.desktop_overlay():
            # Match managed Desktop runtimes: reserve the largest monitor's
            # physical workarea, rather than the bridge's fallback 2x canvas.
            # Only the generated session properties change; user-configured
            # Waydroid width/height and the base properties remain untouched.
            props, report = workarea.boot_props(props, session['wayland_display'], int(session['user_id']))
            logging.info('Default desktop canvas: %s', report)
            # App windows follow their host window only as freeform tasks, so
            # the bridge always starts in that mode. A value saved in /data
            # would still win over this property; init.waydroid.rc applies it
            # again after loading that data (linux.window_mode_init).
            props = [p for p in props if not p.startswith('persist.waydroid.multi_windows=')]
            props.append('persist.waydroid.multi_windows=true')
        if self.nvidia:
            # make_prop precedes its bind mount; base properties are kept for
            # the next Intel/AMD boot, including all user's other settings.
            props = gpu.nvidia.properties(props)
            # Default uses the same GBM/Venus buffers as managed runtimes.
            # Shader warm-up can abort Android 13's RenderEngine before boot:
            # "output buffer not gpu writeable".
            props = gpu.surfaceflinger_properties(props)
        target.write_text('\n'.join(props) + '\n')

    def mount(self, args, images, session):
        if self.sharing: self.sharing.check_thread()
        self.original_mount(args, images, session)
        if self.sharing:
            self.sharing.prepare(Path(self.tools.config.defaults['lxc']) / 'waydroid/config_session')
        if not self.nvidia:
            if self.dri_node:
                dri = self.private_dri(self.dri_node)
                path = Path(self.tools.config.defaults['lxc']) / 'waydroid/config_session'
                with path.open('a') as config:
                    config.write(f'lxc.mount.entry = {dri} dev/dri none bind,ro,dev,create=dir 0 0\n')
            return
        root = Path(self.tools.config.defaults['rootfs'])
        for source, target in gpu.nvidia.image_mounts(root):
            self.tools.helpers.mount.bind_file(args, str(source), str(target))
            self.tools.helpers.run.user(args, ['mount', '-o', 'remount,bind,ro', str(target)])
        # Session config is regenerated by Waydroid on every boot.
        dri = self.private_dri(self.dri_node)
        path = Path(self.tools.config.defaults['lxc']) / 'waydroid/config_session'
        with path.open('a') as config:
            config.write(f'lxc.mount.entry = {self.renderer.directory} dev/venus none bind,ro,create=dir 0 0\n')
            config.write(f'lxc.mount.entry = {dri} dev/dri none bind,ro,dev,create=dir 0 0\n')

    def session_render_node(self, args):
        """The render node stock Waydroid gives this session: the configured
        one, or its own first choice. None when it renders in software."""
        try: node = self.tools.helpers.gpu.getDriNode(args)[0]
        except (OSError, RuntimeError, LookupError, TypeError, AttributeError):
            # Stock Waydroid reports a missing configured node itself; a
            # release without this helper keeps its own device handling.
            return None
        if isinstance(node, str) and re.fullmatch(r'/dev/dri/renderD[0-9]+', node): return node
        return None

    def private_dri(self, node):
        # Stock Waydroid excludes NVIDIA from getDriNode, leaving /dev/dri
        # empty. Even the Venus wrapper needs minigbm to open a render node
        # before dev_create (the wrapper itself allocates through Venus).
        # Match managed runtimes: expose only the selected node, with a
        # private inode so Android ueventd cannot chmod the host device.
        # The read-only directory also keeps ueventd from adding the nodes
        # of the host's other GPUs.
        if not isinstance(node, str) or not re.fullmatch(r'/dev/dri/renderD[0-9]+', node):
            raise RuntimeError('Default requires a DRM render node')
        metadata = Path(node).lstat()
        if not stat.S_ISCHR(metadata.st_mode) or os.major(metadata.st_rdev) != 226:
            raise RuntimeError('Default requires a DRM character device')
        if self.dri is not None:
            raise RuntimeError('Default DRM directory already exists')
        self.dri = Path(tempfile.mkdtemp(prefix='dri-', dir=STATE))
        self.dri.chmod(0o755)
        target = self.dri / Path(node).name
        os.mknod(target, stat.S_IFCHR | 0o666, metadata.st_rdev)
        target.chmod(0o666)  # Do not inherit the service's umask.
        return self.dri

    def watch(self):
        if self.stopping: return True
        try:
            if self.renderer: self.renderer.check()
            if self.tools.helpers.lxc.status(self.args) == 'STOPPED':
                self.timer = None
                self.ime_deadline = None
                # A keyboard-only watch owns nothing that needs cleanup.
                if self.renderer or self.sharing: self.stop(self.args)
                return False
            if self.sharing and self.sharing.active:
                self.sharing.reconcile()
            if self.renderer and not self.snapshots_disabled:
                result = existing.linux.run_bounded('lxc-attach', '-P', '/var/lib/waydroid/lxc', '-n', 'waydroid',
                    '--', '/system/bin/getprop', 'sys.boot_completed', timeout=2, full_output=True,
                    output_limit=256, operation='Default NVIDIA boot check')
                if result.strip() == '1':
                    existing.linux.run_bounded('lxc-attach', '-P', '/var/lib/waydroid/lxc', '-n', 'waydroid',
                        '--', '/system/bin/settings', 'put', 'global', 'enable_task_snapshots', '0', timeout=3,
                        operation='Default NVIDIA snapshot compatibility')
                    self.snapshots_disabled = True
            if self.ime_deadline:
                try:
                    done = existing.ExistingRuntime(Path('/var/lib/anvildroid-controller')).ensure_desktop_ime()
                except (RuntimeError, OSError) as error:
                    done = False
                    logging.debug('Default host keyboard not ready: %s', error)
                if not done and time.monotonic() > self.ime_deadline:
                    logging.warning('Default could not select the AnvilDroid host keyboard')
                if done or time.monotonic() > self.ime_deadline:
                    self.ime_deadline = None
                if not (self.ime_deadline or self.renderer or self.sharing):
                    self.timer = None
                    return False
        except gpu.nvidia.RendererFailure as error:
            logging.error('Default NVIDIA failed: %s', error)
            self.timer = None
            self.stop(self.args)
            return False
        except (RuntimeError, OSError):
            # The container/platform may still be starting. Renderer failures
            # above are fatal; a boot probe is retried without restarting GPU.
            pass
        return True

    def freeze(self, args):
        # An explicit debug session must survive Waydroid's window-idle freeze.
        try:
            lease = Path('/var/lib/anvildroid-controller/adb-default.lease').lstat()
            if stat.S_ISREG(lease.st_mode) and lease.st_uid == 0 and not lease.st_mode & 0o077 and time.time() - lease.st_mtime < 12:
                return
        except (OSError, RuntimeError): pass
        if self.installing_package(args):
            # Android asks for this once, when it goes to sleep. It then stays
            # awake until it next goes to sleep after the installation.
            logging.info('Default freeze skipped: Android is installing a package')
            return
        return self.bounded_freeze(args)

    def bounded_freeze(self, args):
        """Waydroid's freeze waits for the container without a limit. A task in
        uninterruptible disk I/O (Android trimming a /data that lives on the
        host disk) never freezes, and the container manager then hangs with
        it: Stop, Start and status calls never answer. Give up instead and
        leave Android awake; it asks again the next time it goes to sleep."""
        status = self.tools.helpers.lxc.status(args)
        if status != 'RUNNING':
            logging.error('WayDroid container is %s', status)
            return
        lxc = self.tools.config.defaults['lxc']
        try:
            existing.linux.run_bounded('lxc-freeze', '-P', lxc, '-n', 'waydroid', timeout=FREEZE_TIMEOUT,
                                       operation='Default freeze')
            return
        except (OSError, RuntimeError) as error:
            logging.warning('Default freeze did not finish, Android stays awake: %s', error)
        # A half-finished freeze leaves the frozen part stopped: thaw it all.
        existing.linux.run_bounded('lxc-unfreeze', '-P', lxc, '-n', 'waydroid', timeout=30,
                                   operation='Default unfreeze')

    def installing_package(self, args):
        """Android is committing an install, by itself or for AnvilDroid.

        Frozen now, it would keep its install lock across the sleep and its
        watchdog would restart the system process after the next resume.
        Any doubt means no: the freeze then goes ahead as it always did.
        """
        try:
            if self.tools.helpers.lxc.status(args) != 'RUNNING': return False
            output = existing.linux.run_bounded('lxc-attach', '-P', '/var/lib/waydroid/lxc', '-n', 'waydroid',
                '--', '/system/bin/sh', '-c', existing.linux.PACKAGE_SESSIONS, timeout=3, full_output=True,
                output_limit=1024 * 1024, operation='Default package activity check')
        except (OSError, RuntimeError):
            return False
        return self.package_hold.busy(existing.linux.package_sessions(output), time.monotonic())

    def stop(self, args, quit_session=True):
        if self.stopping:
            raise RuntimeError('Default is already stopping')
        self.session_token = None
        try: return self.original_stop(args, quit_session)
        finally: self.close()

    def stop_async(self, args, quit_session, reply, error):
        if self.stopping:
            error(RuntimeError('Default is already stopping'))
            return
        try:
            if self.sharing and self.sharing.active: self.sharing.check_thread()
        except Exception as failure:
            error(failure)
            return
        self.stopping = True
        self.session_token = None
        stop_error = None
        try:
            self.original_stop(args, quit_session)
        except Exception as failure:
            stop_error = failure
        deadline = time.monotonic() + 3
        completed = False

        def finish(failure=None):
            nonlocal completed
            if completed: return
            completed = True
            removal_error = None
            if self.stop_timer is not None:
                try: self.glib.source_remove(self.stop_timer)
                except Exception as caught: removal_error = caught
                finally: self.stop_timer = None
            self.stopping = False
            failure = stop_error or failure or removal_error
            if failure is None: reply()
            else: error(failure)

        def poll():
            if completed: return False
            try:
                # Let the ordinary GLib loop release deferred native Binder
                # references between attempts; never dispatch a nested loop.
                # Every attempt retains the same owner/STOPPED/helper checks.
                self.close(wait=False)
            except default_shares.NamespaceBusy as failure:
                if time.monotonic() < deadline: return True
                finish(failure)
            except Exception as failure:
                finish(failure)
            else:
                finish()
            return False

        if poll():
            try:
                self.stop_timer = self.glib.timeout_add(50, poll)
                if not self.stop_timer:
                    self.stop_timer = None
                    raise RuntimeError('Cannot schedule Default sharing cleanup')
            except Exception as failure:
                finish(failure)

    def close(self, wait=True):
        if self.sharing and self.sharing.active:
            self.sharing.check_thread()
            # Stock hardware_manager owns an inherited namespace and can issue
            # OTA callbacks. Never switch namespaces while that thread survives.
            helper = getattr(self.args, 'hardware_manager', None)
            if helper is not None and helper.is_alive():
                if helper is threading.current_thread():
                    raise RuntimeError('Default sharing cleanup cannot run from its hardware callback thread')
                helper.join(timeout=3)
                if helper.is_alive():
                    raise RuntimeError('Default hardware callbacks did not stop; retaining shared-folder namespace')
            if self.tools.helpers.lxc.status(self.args) != 'STOPPED':
                raise RuntimeError('Default Android is still active; retaining shared-folder namespace')
            # Stock hardware LocalObject handlers form a Python reference
            # cycle. After their owning thread and Android stop, release those
            # unreachable wrappers so their native Binder loopers can exit.
            # The holder guard below still rejects any surviving helper.
            gc.collect()
        self.ime_deadline = None
        if self.timer is not None:
            self.glib.source_remove(self.timer)
            self.timer = None
        if self.renderer:
            try:
                self.renderer.close()
                # Remove only the fixed endpoint and empty directory.
                self.renderer.endpoint.unlink(missing_ok=True)
                try: self.renderer.directory.rmdir()
                except FileNotFoundError: pass
            finally:
                self.renderer = None
        if self.log:
            self.log.close()
            self.log = None
        if self.dri is not None:
            (self.dri / Path(self.dri_node).name).unlink(missing_ok=True)
            self.dri.rmdir()
            self.dri = None
        self.dri_node = None
        self.nvidia = self.snapshots_disabled = False
        if self.sharing and self.sharing.active:
            if wait: self.sharing.close(True)
            else: self.sharing.close(True, wait=False)


# Runs as a short single-threaded child: setns() to a mount namespace needs
# that. It clones the host's mount of one directory and attaches the clone in
# this service's namespace. x86_64 syscall numbers: setns 308, open_tree 428,
# move_mount 429. The path is the only argument and is checked by the caller.
ATTACH_HOST_MOUNT = r"""
import ctypes, os, sys
libc = ctypes.CDLL(None, use_errno=True)
libc.syscall.restype = ctypes.c_long
path = sys.argv[1].encode()
def call(name, *args):
    if libc.syscall(*args) < 0:
        error = ctypes.get_errno()
        raise OSError(error, name + ': ' + os.strerror(error))
ours = os.open('/proc/self/ns/mnt', os.O_RDONLY)
host = os.open('/proc/1/ns/mnt', os.O_RDONLY)
call('setns', ctypes.c_long(308), ctypes.c_int(host), ctypes.c_int(0x00020000))
tree = libc.syscall(ctypes.c_long(428), ctypes.c_int(-100), ctypes.c_char_p(path), ctypes.c_uint(1 | 0x80000))
if tree < 0:
    error = ctypes.get_errno()
    raise OSError(error, 'open_tree: ' + os.strerror(error))
call('setns', ctypes.c_long(308), ctypes.c_int(ours), ctypes.c_int(0x00020000))
call('move_mount', ctypes.c_long(429), ctypes.c_int(tree), ctypes.c_char_p(b''), ctypes.c_int(-100),
     ctypes.c_char_p(path), ctypes.c_uint(4))
"""


def sync_user_runtime(user_id, base=Path('/run/user'), host=Path('/proc/1/root'), run=None, mounted=os.path.ismount):
    """Show the desktop user's runtime directory in this private mount namespace.

    This service usually starts at boot, before anyone logs in. The tmpfs that
    appears at /run/user/<uid> at login is a new host mount and never reaches
    this namespace, so the session's Wayland and audio sockets would be missing
    and the container could not start. A later login replaces that tmpfs again.
    Returns True when the directory was attached."""
    uid = str(user_id)
    if not uid.isdecimal() or len(uid) > 10:
        return False
    local = base / uid
    try:
        theirs = (host / local.relative_to('/')).stat()
    except OSError:
        return False                      # nobody is logged in: nothing to show
    try:
        ours = local.stat()
        if (ours.st_dev, ours.st_ino) == (theirs.st_dev, theirs.st_ino):
            return False                  # already the same directory
    except FileNotFoundError:
        local.mkdir(mode=0o700, parents=True)
    run = run or (lambda *argv: existing.linux.run_bounded(*argv, timeout=10, operation='Desktop session folder'))
    if mounted(local):
        run('umount', '-l', local)        # the folder of an earlier login
    run(sys.executable, '-I', '-S', '-c', ATTACH_HOST_MOUNT, local)
    run('mount', '--make-private', local)
    return True


def main():
    if os.geteuid() != 0: raise RuntimeError('Waydroid system integration requires root')
    # Stock Binder is used by host clients as well as Android. Prepare it in
    # this inherited namespace; a short exec child keeps stock imports/threads
    # out of the parent until its private mount baseline exists.
    existing.linux.run_bounded(sys.executable, __file__, '--prepare-host-binder',
                              timeout=30, operation='Default host Binder preparation')
    # This must precede importing stock Waydroid (which may create threads).
    # All subsequent container sessions inherit only this private baseline.
    original_mnt = os.readlink('/proc/self/ns/mnt')
    os.unshare(os.CLONE_NEWNS)
    subprocess.run(['mount', '--make-rprivate', '/'], check=True, capture_output=True)
    if os.readlink('/proc/self/ns/mnt') == original_mnt:
        raise RuntimeError('System Waydroid needs a private mount namespace')
    prepare_native_thread_pool()
    launcher = Path('/usr/bin/waydroid').resolve(strict=True)
    sys.path.insert(0, str(launcher.parent))
    import tools
    from gi.repository import GLib
    integration = Integration(tools, GLib, original_mnt)
    integration.install()
    # RuntimeDirectory is created by systemd, owned by root, not caller input.
    info = STATE.lstat()
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != 0 or info.st_mode & 0o022:
        raise RuntimeError('Unsafe system Waydroid runtime directory')
    integration.publish()
    atexit.register(integration.close)
    atexit.register(lambda: MARKER.unlink(missing_ok=True))
    sys.argv = [str(launcher), 'container', 'start']
    os.umask(0o022)
    return tools.main()


if __name__ == '__main__':
    if sys.argv[1:] == ['--prepare-host-binder']:
        host_binder_child()
    else:
        sys.exit(main())

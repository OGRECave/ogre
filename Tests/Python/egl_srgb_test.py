"""Regression test for the offscreen EGL pbuffer sRGB path.

Offscreen tools cannot rely on an sRGB window surface; with
"sRGB Gamma Conversion" enabled the pbuffer itself must be created in the sRGB
color space and report hardware gamma.
"""

import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.getcwd())
import _Ogre as Ogre  # noqa: E402

try:
    import _Bites as Bites  # noqa: E402
except ImportError:
    Bites = None


def _plugins_cfg():
    cwd = Path.cwd()
    for path in (cwd / "plugins.cfg", cwd.parent / "bin" / "plugins.cfg"):
        if path.is_file():
            return path
    return None


@unittest.skipUnless(Bites and _plugins_cfg() and sys.platform.startswith("linux"),
                     "offscreen EGL pbuffer test requires Linux, EGL and Bites")
class EglPbufferSrgbTest(unittest.TestCase):
    def test_pbuffer_honours_srgb_option(self):
        class App(Bites.ApplicationContextBase):
            def __init__(self, gamma):
                Bites.ApplicationContextBase.__init__(self, "EglSrgbTest")
                self.gamma = gamma

            def createRoot(self):
                if self.getRoot():
                    return
                Bites.ApplicationContextBase.createRoot(self)

            def oneTimeConfig(self):
                root = self.getRoot()
                render_system = root.getRenderSystemByName("OpenGL 3+ Rendering Subsystem")
                if render_system is None:
                    return False
                root.setRenderSystem(render_system)
                render_system.setConfigOption("sRGB Gamma Conversion", "Yes" if self.gamma else "No")
                return True

        with tempfile.TemporaryDirectory() as tmp:
            shutil.copy2(_plugins_cfg(), Path(tmp) / "plugins.cfg")
            old_env = {key: os.environ.get(key) for key in
                       ("DISPLAY", "WAYLAND_DISPLAY", "SDL_VIDEODRIVER", "OGRE_CONFIG_DIR")}
            for key in ("DISPLAY", "WAYLAND_DISPLAY", "SDL_VIDEODRIVER"):
                os.environ.pop(key, None)
            os.environ["OGRE_CONFIG_DIR"] = tmp
            try:
                for gamma in (False, True):
                    app = App(gamma)
                    try:
                        app.initApp()
                    except RuntimeError as exc:
                        self.skipTest(f"EGL GL3+ window unavailable: {exc}")
                    self.assertEqual(app.getRenderWindow().isHardwareGammaEnabled(), gamma)
                    app.closeApp()
            finally:
                for key, value in old_env.items():
                    if value is None:
                        os.environ.pop(key, None)
                    else:
                        os.environ[key] = value


if __name__ == "__main__":
    unittest.main()

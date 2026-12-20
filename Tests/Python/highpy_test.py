"""Exercise the HighPy API on Linux/EGL from the build's lib directory."""

import importlib.util
import os
from pathlib import Path
import sys
import tempfile
import unittest

# Load the package using the source files, generated SWIG proxies and built modules.
source = Path(__file__).resolve().parents[2]
python_dir = Path("Components/Python")
spec = importlib.util.spec_from_file_location(
    "Ogre", source / python_dir / "__init__.py",
    submodule_search_locations=[str(source / python_dir), str(Path.cwd().parent / python_dir), str(Path.cwd())])
Ogre = sys.modules["Ogre"] = importlib.util.module_from_spec(spec)
spec.loader.exec_module(Ogre)
import Ogre.HighPy as ohi


class HighPyTest(unittest.TestCase):
    def test_animation_in_one_window(self):
        ohi.user_resource_locations.add(source / "Samples/Media/models")
        ohi.window_create("view", (160, 120))
        self.addCleanup(ohi._ctx.closeApp)
        ohi.window_create("other", (64, 64))
        Ogre.MaterialManager.getSingleton().create("Examples/Robot", Ogre.RGN_DEFAULT).setLightingEnabled(False)
        ohi.mesh_show("view", "robot.mesh", position=(0, -50, -180))
        root = Ogre.Root.getSingleton()
        camera = root.getRenderTarget("view").getViewport(0).getCamera()
        robot = camera.getSceneManager().getEntity("robot.mesh")
        walk = robot.getAnimationState("Walk")
        walk.setEnabled(True)

        class Counter(Ogre.RenderTargetListener):
            updates = 0

            def preRenderTargetUpdate(self, event):
                self.updates += 1

        counter = Counter()
        other = root.getRenderTarget("other")
        other.addListener(counter)
        self.addCleanup(other.removeListener, counter)
        ohi.window_draw("view")
        first = bytes(ohi.window_pixel_data("view"))
        walk.setTimePosition(0.25)
        ohi.window_draw("view")
        second = bytes(ohi.window_pixel_data("view"))
        self.assertTrue(any(first) and any(second), "robot not visible")
        self.assertTrue(first != second, "walk pose did not change")
        self.assertEqual(counter.updates, 0)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        os.environ.pop("DISPLAY", None)
        os.environ.pop("WAYLAND_DISPLAY", None)
        os.environ.update(HOME=tmp, OGRE_CONFIG_DIR=tmp, SDL_VIDEODRIVER="dummy")
        Path(tmp, "plugins.cfg").write_text(f"PluginFolder={Path.cwd()}\nPlugin=RenderSystem_GL3Plus\n")
        Path(tmp, "resources.cfg").write_text(
            f"[OgreInternal]\nFileSystem={source}/Media/Main\nFileSystem={source}/Media/RTShaderLib\n")
        ohi.user_resource_locations.add(tmp)
        unittest.main()

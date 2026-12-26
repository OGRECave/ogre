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


def close_app():
    ohi._ctx.closeApp()
    ohi._ctx = None


class HighPyTest(unittest.TestCase):
    def test_shutdown_with_retained_shaders(self):
        ohi.window_create("view", (64, 64))
        self.addCleanup(close_app)
        manager = Ogre.GpuProgramManager.getSingleton()
        code = "#version 150\nvoid main() { gl_Position = vec4(0.0); }"
        args = code, Ogre.GPT_VERTEX_PROGRAM, "glsl"
        loaded = manager.loadFromString("loaded", Ogre.RGN_DEFAULT, *args)
        Ogre.ResourceGroupManager.getSingleton().createResourceGroup("private", False)
        prepared = manager.createProgramFromString("prepared", "private", *args)
        prepared.createParameters()
        self.assertTrue(loaded.isLoaded())
        self.assertTrue(prepared.isPrepared())

        # Keep both references until after the renderer has been destroyed.
        self.doCleanups()
        self.assertFalse(loaded.isLoaded())
        self.assertFalse(prepared.isPrepared())
        del loaded, prepared

    def test_render_to_texture(self):
        ohi.window_create("view", (160, 120))
        self.addCleanup(close_app)
        ohi.mesh_show("view", "Prefab_Cube", position=(0, 0, -250))
        ohi.point_light("view", position=(100, 150, 0))

        ## [highpy_rtt]
        import Ogre

        window = Ogre.Root.getSingleton().getRenderTarget("view")
        camera = window.getViewport(0).getCamera()
        texture = Ogre.TextureManager.getSingleton().createManual(
            "Preview", Ogre.RGN_DEFAULT, Ogre.TEX_TYPE_2D, 320, 240, 0,
            Ogre.PF_BYTE_RGBA, Ogre.TU_RENDERTARGET)
        target = texture.getBuffer().getRenderTarget()
        target.setAutoUpdated(False)
        target.addViewport(camera)
        target.update()
        ## [highpy_rtt]

        def read_texture():
            pixels = memoryview(bytearray(320 * 240 * 4)).cast("B", (240, 320, 4))
            box = Ogre.PixelBox(pixels)
            target.copyContentsToMemory(box, box)
            return bytes(pixels)

        first = read_texture()
        target.setAutoUpdated(True)  # window_draw still updates only the named window
        ohi.mesh_hide("view", "Prefab_Cube")
        ohi.window_draw("view")
        self.assertEqual(ohi.window_pixel_data("view").shape, (120, 160, 3))
        self.assertEqual(read_texture(), first)
        target.update()
        self.assertNotEqual(read_texture(), first)

    def test_animation_in_one_window(self):
        ohi.user_resource_locations.add(source / "Samples/Media/models")
        ohi.window_create("view", (160, 120))
        self.addCleanup(close_app)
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

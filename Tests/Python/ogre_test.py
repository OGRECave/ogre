"""Tests of the Ogre Python bindings, run from the directory of the _Ogre module."""

import gc
import os
import struct
import sys
import unittest
import weakref
from pathlib import Path

sys.path.insert(0, os.getcwd())
# Python 3.8+ on Windows ignores PATH when loading the DLLs of extension modules
if "OGRE_DLL_DIR" in os.environ:
    os.add_dll_directory(os.environ["OGRE_DLL_DIR"])
import _Ogre as Ogre  # noqa: E402

try:
    import _Bites as Bites  # noqa: E402
except ImportError:
    Bites = None

try:
    import _ImGui as ImGui  # noqa: E402
except ImportError:
    ImGui = None

try:
    import numpy as np  # noqa: E402
except ImportError:
    np = None


class SequenceTest(unittest.TestCase):
    def test_index_out_of_range(self):
        for value in (Ogre.Vector3(1, 2, 3), Ogre.Quaternion(1, 0, 0, 0), Ogre.ColourValue(1, 0, 0, 1)):
            n = len(value)
            self.assertEqual(len(list(value)), n)
            with self.assertRaises(IndexError):
                value[n]
            with self.assertRaises(IndexError):
                value[n] = 1

    def test_matrix_index(self):
        m = Ogre.Matrix4(1, 0, 0, 1, 0, 1, 0, 2, 0, 0, 1, 3, 0, 0, 0, 1)
        self.assertEqual(m[0, 0], 1)
        self.assertEqual(m[1, 3], 2)
        with self.assertRaises(IndexError):
            m[4, 0]
        for invalid in (0, (0,), (0, 1, 2), ("a", 0)):
            with self.assertRaises(TypeError):
                m[invalid]

    def test_sequence_arguments(self):
        plane = Ogre.Plane(Ogre.Vector3(0, 1, 0), 0)
        self.assertEqual(plane.getDistance((0, 5, 0)), 5)
        self.assertEqual(plane.getDistance([0, 5, 0]), 5)

        # getDistance is not overloaded, so only the argument conversion checks the input
        for invalid in ((0, 5), (0, 5, 0, 9), 5, (x for x in (0, 5, 0)), ("a", 1, 1)):
            with self.assertRaises(TypeError):
                plane.getDistance(invalid)

    def test_vector3f_arguments(self):
        pose = Ogre.Pose(0)
        pose.addVertex(0, (1.0, 2.0, 3.0))
        pose.addVertex(1, Ogre.Vector3(4.0, 5.0, 6.0))

    def test_vector4f_arguments(self):
        light = Ogre.Light()
        light.setCustomParameter(0, (1.0, 2.0, 3.0, 4.0))
        self.assertEqual(tuple(light.getCustomParameter(0)), (1.0, 2.0, 3.0, 4.0))
        light.setCustomParameter(1, Ogre.Vector4(5.0, 6.0, 7.0, 8.0))
        self.assertEqual(tuple(light.getCustomParameter(1)), (5.0, 6.0, 7.0, 8.0))
        with self.assertRaises(TypeError):
            light.setCustomParameter(2, (1.0, 2.0, 3.0))


@unittest.skipUnless(ImGui, "ImGui bindings not built")
class ImGuiSequenceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        ImGui.CreateContext()
        io = ImGui.GetIO()
        io.DisplaySize = ImGui.ImVec2(800, 600)
        io.DeltaTime = 1.0 / 60.0
        io.BackendFlags |= ImGui.BackendFlags_RendererHasTextures

    @classmethod
    def tearDownClass(cls):
        ImGui.DestroyContext()

    def begin_frame(self):
        ImGui.NewFrame()
        ImGui.Begin(self.id())

    def end_frame(self):
        ImGui.End()
        ImGui.Render()

    def test_imvec4_arguments(self):
        style = ImGui.GetStyle()
        cases = (([0.1, 0.2, 0.3, 0.4], (0.1, 0.2, 0.3, 0.4)),
                 ((0.5, 0.6, 0.7, 0.8), (0.5, 0.6, 0.7, 0.8)),
                 (ImGui.ImVec4(0.2, 0.3, 0.4, 0.5), (0.2, 0.3, 0.4, 0.5)))
        for i, (value, expected) in enumerate(cases):
            style.setColor(i, value)
            color = style.getColor(i)
            self.assertAlmostEqual(color.x, expected[0], places=5)
            self.assertAlmostEqual(color.y, expected[1], places=5)
            self.assertAlmostEqual(color.z, expected[2], places=5)
            self.assertAlmostEqual(color.w, expected[3], places=5)

        for invalid in ([0.1, 0.2, 0.3], (0.1, 0.2, 0.3, 0.4, 0.5), 5, ("a", 0.2, 0.3, 0.4), ImGui.ImVec2(1, 2)):
            with self.assertRaises(TypeError):
                style.setColor(0, invalid)

    def test_imvec2_arguments(self):
        ImGui.SetNextWindowPos([1, 2])
        ImGui.SetNextWindowSize((3, 4))
        ImGui.SetNextWindowPos(ImGui.ImVec2(1, 2), 0, [0.5, 0.5])
        ImGui.PushStyleVar(ImGui.StyleVar_FramePadding, [6, 4])
        ImGui.PopStyleVar()

        for invalid in ([1], (1, 2, 3), 5, ("a", 2), ImGui.ImVec4(1, 2, 3, 4)):
            with self.assertRaises(TypeError):
                ImGui.SetNextWindowSize(invalid)

    def test_plot_buffer_arguments(self):
        self.begin_frame()
        try:
            values = memoryview(bytearray(12)).cast("f", (3,))
            ImGui.PlotLines(self.id(), values)
            ImGui.PlotHistogram(self.id(), values)
            with self.assertRaises(TypeError):
                ImGui.PlotLines(self.id(), memoryview(bytearray(3)))
        finally:
            self.end_frame()

    def test_input_text_buffers(self):
        self.begin_frame()
        try:
            buf = bytearray(b"hello\0" + b"\0" * 58)
            self.assertIsInstance(ImGui.InputText(self.id(), buf), bool)
            self.assertIsInstance(ImGui.InputTextMultiline(self.id(), buf, (100, 20)), bool)
            self.assertIsInstance(ImGui.InputTextWithHint(self.id(), "hint", buf), bool)
            with self.assertRaises(TypeError):
                ImGui.InputText(self.id(), "immutable")
            with self.assertRaises(TypeError):
                ImGui.InputText(self.id(), bytearray(b"no null"))
        finally:
            self.end_frame()


@unittest.skipUnless(np, "numpy not installed")
class NumpyTest(unittest.TestCase):
    def test_scalar_arguments(self):
        # np.float32 and np.int64 are not float or int subclasses
        pts = np.array([[1, 2, 3]], dtype=np.float32)
        self.assertEqual(Ogre.Vector3(*pts[0]), Ogre.Vector3(1, 2, 3))
        self.assertEqual(Ogre.Vector3(*np.arange(3)), Ogre.Vector3(0, 1, 2))
        self.assertEqual(Ogre.Radian(np.float32(0.5)).valueRadians(), 0.5)
        self.assertEqual(Ogre.MemoryDataStream(np.uint32(16)).size(), 16)

        # floats select the float overload, integers the uint8 overload
        buf = bytearray(4)
        Ogre.PixelUtil.packColour(*np.array([1, 0, 0, 1], np.float32), Ogre.PF_BYTE_RGBA, buf)
        self.assertEqual(list(buf), [255, 0, 0, 255])
        Ogre.PixelUtil.packColour(*np.array([1, 0, 0, 1], np.uint8), Ogre.PF_BYTE_RGBA, buf)
        self.assertEqual(list(buf), [1, 0, 0, 1])

        with self.assertRaises(TypeError):
            Ogre.MemoryDataStream(np.float32(16))


class ImageFormatTest(unittest.TestCase):
    """The pixel format follows both the channel count and the data type of the buffer."""

    def test_format_from_buffer(self):
        cases = (
            ("B", 1, Ogre.PF_L8), ("B", 3, Ogre.PF_BYTE_RGB), ("B", 4, Ogre.PF_BYTE_RGBA),
            ("H", 1, Ogre.PF_L16), ("H", 3, Ogre.PF_SHORT_RGB), ("H", 4, Ogre.PF_SHORT_RGBA),
            ("f", 1, Ogre.PF_FLOAT32_R), ("f", 3, Ogre.PF_FLOAT32_RGB), ("f", 4, Ogre.PF_FLOAT32_RGBA),
        )
        for dtype, channels, expected in cases:
            size = 2 * 2 * channels * struct.calcsize(dtype)
            data = memoryview(bytearray(size)).cast(dtype, (2, 2, channels))
            img = Ogre.Image()
            img.loadDynamicImage(data)
            self.assertEqual(Ogre.PixelUtil.getFormatName(img.getFormat()),
                             Ogre.PixelUtil.getFormatName(expected), (dtype, channels))
            self.assertEqual(img.getSize(), data.nbytes)
            self.assertEqual(Ogre.PixelBox(data).format, expected)

    def test_float_colour(self):
        data = memoryview(bytearray(4 * 3 * 4)).cast("f", (2, 2, 3))
        data[0, 0, 0], data[0, 0, 1], data[0, 0, 2] = 0.25, 0.5, 0.75
        img = Ogre.Image()
        img.loadDynamicImage(data)
        self.assertEqual(img.getColourAt(0, 0, 0), Ogre.ColourValue(0.25, 0.5, 0.75, 1))

    def test_unsupported_data_type(self):
        data = memoryview(bytearray(2 * 2 * 3 * 8)).cast("d", (2, 2, 3))
        with self.assertRaises(ValueError):
            Ogre.Image().loadDynamicImage(data)


class BufferLifetimeTest(unittest.TestCase):
    """Image and PixelBox only borrow the pixels, so the wrapper must keep the buffer alive."""

    def test_buffer_lifetime(self):
        import gc
        import weakref

        for wrap in ("Image", "ImageConstructor", "PixelBox", "PixelBoxExtents"):
            # a memoryview is the stdlib buffer type that supports both ndim and weak references
            data = memoryview(bytearray(8 * 8 * 4)).cast("B", (8, 8, 4))
            ref = weakref.ref(data)
            if wrap == "Image":
                obj = Ogre.Image()
                obj.loadDynamicImage(data)
            elif wrap == "ImageConstructor":
                # must not take ownership of the buffer, which is not allocated by Ogre
                obj = Ogre.Image(Ogre.PF_BYTE_RGBA, 8, 8, 1, data)
            elif wrap == "PixelBox":
                obj = Ogre.PixelBox(data)
            else:
                obj = Ogre.PixelBox(Ogre.Box(0, 0, 8, 8), Ogre.PF_BYTE_RGBA, data)
            del data
            gc.collect()
            self.assertIsNotNone(ref())
            self.assertEqual(obj.getWidth(), 8)
            del obj
            gc.collect()
            self.assertIsNone(ref())

    def test_pixelbox_keeps_image_alive(self):
        img = Ogre.Image(Ogre.PF_BYTE_RGBA, 8, 8)
        img.setColourAt(Ogre.ColourValue(1, 0, 0, 1), 0, 0, 0)
        ref = weakref.ref(img)
        box = img.getPixelBox()
        del img
        gc.collect()
        self.assertIsNotNone(ref())
        sub = box.getSubVolume(Ogre.Box(0, 0, 4, 4))
        del box
        gc.collect()
        self.assertIsNotNone(ref())
        self.assertEqual(sub.getColourAt(0, 0, 0), Ogre.ColourValue(1, 0, 0, 1))
        del sub
        gc.collect()
        self.assertIsNone(ref())


@unittest.skipUnless(Bites, "OgreBites bindings not built")
class ListenerChainTest(unittest.TestCase):
    def test_chain_keeps_its_listeners_alive(self):
        class Listener(Bites.InputListener):
            pass

        listener = Listener()
        ref = weakref.ref(listener)
        chain = Bites.InputListenerChain([listener])
        del listener
        gc.collect()
        self.assertIsNotNone(ref())

        del chain
        gc.collect()
        self.assertIsNone(ref())


@unittest.skipUnless(Bites, "OgreBites bindings not built")
class CloseAppTest(unittest.TestCase):
    def test_close_without_root_is_safe(self):
        app = Bites.ApplicationContextBase("CloseAppTest")
        app.closeApp()
        app.closeApp()


def _plugins_cfg():
    cwd = Path.cwd()
    for path in (cwd / "plugins.cfg", cwd.parent / "bin" / "plugins.cfg"):
        if path.is_file():
            return path
    return None


@unittest.skipUnless(Bites and _plugins_cfg(), "plugins.cfg or OgreBites not found")
class CameraManTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.log = Ogre.LogManager()
        cls.log.createLog("ogre_test.log", True, False, True)
        cls.root = Ogre.Root(str(_plugins_cfg()), "", "")
        cls.scene = cls.root.createSceneManager("DefaultSceneManager")

    @classmethod
    def tearDownClass(cls):
        cls.root.shutdown()
        del cls.root, cls.log

    def test_python_mouse_handlers_are_called_through_the_listener(self):
        class Cam(Bites.CameraMan):
            def __init__(self, node):
                super().__init__(node)
                self.calls = []

            def mouseMoved(self, evt):
                self.calls.append("moved")
                return True

            def mousePressed(self, evt):
                self.calls.append("pressed")
                return True

        node = self.scene.getRootSceneNode().createChildSceneNode()
        cam = Cam(node)
        chain = Bites.InputListenerChain([cam])

        moved = Bites.MouseMotionEvent()
        moved.x, moved.y, moved.xrel, moved.yrel = 1, 2, 3, 4
        pressed = Bites.MouseButtonEvent()
        pressed.x, pressed.y, pressed.button, pressed.clicks = 1, 2, Bites.BUTTON_LEFT, 1

        self.assertTrue(chain.mouseMoved(moved))
        self.assertTrue(chain.mousePressed(pressed))
        self.assertEqual(cam.calls, ["moved", "pressed"])


class EmptySharedPtrTest(unittest.TestCase):
    """Python spells an empty SharedPtr as None."""

    @classmethod
    def setUpClass(cls):
        cls.log = Ogre.LogManager()
        cls.log.createLog("ogre_test.log", True, False, True)
        cls.root = Ogre.Root("", "", "")

    @classmethod
    def tearDownClass(cls):
        Ogre.MaterialManager.getSingleton().removeAll()
        del cls.root, cls.log

    def unit(self):
        material = Ogre.MaterialManager.getSingleton().create(self.id(), Ogre.RGN_DEFAULT)
        return material, material.createTechnique().createPass().createTextureUnitState()

    def test_none_is_an_empty_argument(self):
        _material, unit = self.unit()
        unit._setTexturePtr(None)
        with self.assertRaises(TypeError):
            unit._setTexturePtr(5)

    def test_an_empty_result_is_none(self):
        manager = Ogre.MaterialManager.getSingleton()
        self.assertIsNone(manager.getByName("missing", Ogre.RGN_DEFAULT))  # by value
        _material, unit = self.unit()
        self.assertIsNotNone(manager.getByName(self.id(), Ogre.RGN_DEFAULT))
        self.assertIsNone(unit._getTexturePtr())  # by reference
        unit._setTexturePtr(unit._getTexturePtr())

    def test_none_from_director_is_an_empty_result(self):
        class Loader(Ogre.ResourceLoadingListener):
            def __init__(self):
                Ogre.ResourceLoadingListener.__init__(self)
                self.calls = []

            def resourceLoading(self, name, group, resource):
                self.calls.append(name)
                return None

        rgm = Ogre.ResourceGroupManager.getSingleton()
        group = self.id()
        rgm.createResourceGroup(group, False)
        loader = Loader()
        rgm.setLoadingListener(loader)
        try:
            self.assertIsNone(rgm.openResource("missing.txt", group, None, False))
            self.assertEqual(loader.calls, ["missing.txt"])
        finally:
            rgm.setLoadingListener(None)
            rgm.destroyResourceGroup(group)


class PathLikeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.log = Ogre.LogManager()
        cls.log.createLog("ogre_test.log", True, False, True)
        cls.root = Ogre.Root("", "", "")

    @classmethod
    def tearDownClass(cls):
        del cls.root, cls.log

    def test_path_arguments(self):
        rgm = Ogre.ResourceGroupManager.getSingleton()
        group = self.id()
        rgm.createResourceGroup(group, False)
        try:
            rgm.addResourceLocation(Path.cwd(), "FileSystem", group)
            self.assertTrue(rgm.resourceLocationExists(Path.cwd(), group))
            with self.assertRaises(TypeError):
                rgm.resourceLocationExists(Path.cwd(), Path.cwd())
        finally:
            rgm.destroyResourceGroup(group)


if __name__ == "__main__":
    unittest.main()

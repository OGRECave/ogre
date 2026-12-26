# Working with Python {#working-with-numpy}

%Ogre features a %Python component that automatically generates bindings from the C++ headers. This allows you to use Ogre in your %Python code with an API that largely mirrors the C++ API, meaning you can often refer to the existing C++ documentation and tutorials.

Beyond this direct mapping, the bindings also support standard %Python protocols. This enables a more "pythonic" workflow, especially when integrating with other libraries like NumPy.

Additionally, %Ogre provides a high-level API called HighPy, designed for convenience and rapid development by abstracting away many of the engine's lower-level details.

@tableofcontents

# HighPy: A High-Level API {#python-highpy}

HighPy sets up OGRE for you. Each window has its own scene manager, camera and
viewport. The following example renders one frame using OGRE's built-in cube.

```py
import Ogre.HighPy as ohi

ohi.window_create("view", (800, 600))
ohi.mesh_show("view", "Prefab_Cube", position=(0, 0, -250))
ohi.point_light("view", position=(100, 150, 0))
ohi.window_draw("view")
ohi.imwrite("preview.png", ohi.window_pixel_data("view"))
```

On Linux with EGL, GL3+ and SDL, run this script without a display using
`env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEODRIVER=dummy python preview.py`.
OGRE renders into an EGL pbuffer. The PNG example requires an image codec
such as Codec_STBI. See @ref setupHeadless for the SDL and EGL requirements.

## Working with the scene

- **Load your own mesh.** Add `ohi.user_resource_locations.add("assets")` before
  the first `window_create()`. Pass a resource name such as `"robot.mesh"` to
  `mesh_show()`. The Assimp codec also loads glTF and OBJ.
- **Use a calibrated camera.** Pass `ohi.AXES_ZFORWARD_YDOWN` to `window_create()`
  for OpenCV coordinates and call `ohi.camera_intrinsics("view", K, (width, height))`.
- **Work with images.** Use `ohi.imshow("view", image)` for a background image.
  After drawing, `numpy.asarray(ohi.window_pixel_data("view"))` gives an RGB array.
  To read a depth texture, enable its compositor with `window_compositor()`
  and pass the compositor and texture names to `window_pixel_data()`.

To add an interactive ImGui overlay, replace the draw and save calls above
with the following code. HighPy calls `ui_callback()` each time it draws the
window. Add your own widgets there.

```py
import Ogre.ImGui as ImGui

def ui_callback():
    ImGui.ShowDemoWindow()

ohi.window_use_imgui("view", ui_callback)
while ohi.window_draw("view") != 27:
    pass
```

See Python.HighPy for the complete API and @ref python-numpy for buffer access.

## Render to a texture {#python-rtt}

For a screenshot, use `window_pixel_data()` as above. To use the result in
another material or render at a different resolution, create a texture with
Ogre::TU_RENDERTARGET. This works with a desktop window or an EGL pbuffer.

Run this after the cube example. The texture shares the camera of the
HighPy window named `view` and uses the same aspect ratio.

@snippet{trimleft} Tests/Python/highpy_test.py highpy_rtt

- `ohi.window_draw("view")` updates that window and its compositor chain.
  Call `target.update()` when the independent texture needs a new frame.
  With an Ogre::Root::renderOneFrame loop, omit `setAutoUpdated(False)`
  to update the texture every frame.
- To sample the result on the GPU, bind `texture.getName()` to a texture
  unit in the consuming pass. Keep the receiving object out of the texture's
  viewport to avoid sampling the texture while writing to it.
- For a file, call `target.writeContentsToFile("texture.png")`. For CPU
  access, use Ogre::RenderTarget::copyContentsToMemory as in @ref python-numpy.
  If a compositor already renders the texture, use
  `ohi.window_pixel_data("view", compositor_name, texture_name)` after
  `window_draw()` instead of creating another target.

When managing your own OgreBites::ApplicationContext, release Python
references to renderer resources such as textures and GPU programs before
calling `closeApp()`. A Python reference can keep a resource alive after
the plugin that implements it has been unloaded.

# NumPy Interoperability {#python-numpy}

The %Python bindings support the standard python protocols.
In this tutorial, we will look how we can advantage of this to achieve numpy Interoperability in a pythonic way.

@note this tutorial can be [run live in Google Colab here](https://colab.research.google.com/github/OGRECave/ogre/blob/master/Samples/Python/numpy_sample.ipynb).

We start with a simple 3 channel python array representing a green gradient:

@snippet Samples/Python/numpy_sample.py numpy_image

![](numpy_arr.png)

To be able to load it into %Ogre we now have to convert it to `Ogre.Image`.
The underlying C++ API takes a raw `uchar*`. However, the python bindings accept any object
implementing the Buffer Protocol. This means we can pass the numpy array as is.

@snippet Samples/Python/numpy_sample.py np_to_ogre

Note that `Ogre.Image` is merely a view on the underlying array and no data is copied.
While this is efficient, it also means that you have to ensure that the array does not get out of scope manually.
Otherwise the application will crash due to accessing an invalid pointer.

For completeness we also create a small scene where we map the texture on a screen-centred rectangle.
@snippet Samples/Python/numpy_sample.py apply_to_rect

As the rectangle does not cover the full scene, we also set a background colour
@snippet Samples/Python/numpy_sample.py py_to_primitive
Here, the standard python sequence protocol is used. Therefore, the data is copied.

Finally, we want read-back rendered image into an array. To avoid superficial copies of the data, we again allocate the memory with numpy:

@snippet Samples/Python/numpy_sample.py ogre_to_np

Now we can store the image to disk using pyplot.

@snippet Samples/Python/numpy_sample.py zero_copy_view

@note There is also Ogre::RenderTarget::writeContentsToFile if you do not need the pixel data in Python.

![](numpy_final.png)

# Export a mesh without a window {#python-offline-mesh}

Run `Samples/Python/offline_mesh.py` to write `quad.mesh` using CPU buffers.
The vertex declaration matches the three `float32` coordinates in each row.
The index buffer holds one `uint16` per index, so two triangles need six entries.

Ogre::HardwareBuffer::writeData accepts a writable, C-contiguous NumPy array
directly. The offset and length are in bytes. Use `array.nbytes` for the length.
Once the positions are in the buffer, `_updateBoundsFromVertexBuffers(False)`
computes the box and the radius about the mesh origin without adding padding.

@include Samples/Python/offline_mesh.py

# Running Background Threads {#python-background-threads}

By default, the Python bindings do not release the GIL (Global Interpreter Lock) during rendering.
This design choice prioritizes performance by avoiding the overhead of constantly re-acquiring the GIL. However, it means that other Python threads will be blocked and unable to run concurrently with the rendering loop.

For example, the following code will not work as you might expect:

```py
import threading

def printer():
    for _ in range(15):
        print("Thread")

threading.Thread(target=printer).start()
root.startRendering()
```

The "printer" Thread will be blocked until the rendering is finished.

To enable background threads to run, you can call `root.allowPyThread()`. This will instruct Ogre to release the GIL while waiting for vsync, allowing other Python threads to run during this idle time.
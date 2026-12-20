"""Export an indexed quad from NumPy without a render system or window."""

import numpy as np
import Ogre


def export_mesh(root, buffers):
    positions = np.array([[0, 0, 0], [2, 0, 0], [2, 1, 0], [0, 1, 0]], dtype=np.float32)
    triangles = np.array([[0, 1, 2], [0, 2, 3]], dtype=np.uint16)

    mesh = root.getMeshManager().createManual("quad", Ogre.RGN_DEFAULT)
    mesh.createVertexData()
    vertices = mesh.sharedVertexData
    vertices.vertexDeclaration.addElement(0, 0, Ogre.VET_FLOAT3, Ogre.VES_POSITION)
    vertices.vertexCount = len(positions)
    vb = buffers.createVertexBuffer(positions.strides[0], vertices.vertexCount, Ogre.HBU_CPU_ONLY)
    vb.writeData(0, positions.nbytes, positions, True)
    vertices.vertexBufferBinding.setBinding(0, vb)

    sub = mesh.createSubMesh()
    sub.operationType = Ogre.RenderOperation.OT_TRIANGLE_LIST
    ib = buffers.createIndexBuffer(Ogre.HardwareIndexBuffer.IT_16BIT, triangles.size, Ogre.HBU_CPU_ONLY)
    ib.writeData(0, triangles.nbytes, triangles, True)
    sub.indexData.indexBuffer = ib
    sub.indexData.indexCount = triangles.size

    mesh._updateBoundsFromVertexBuffers(False)
    Ogre.MeshSerializer().exportMesh(mesh, "quad.mesh")


if __name__ == "__main__":
    buffers = Ogre.DefaultHardwareBufferManager()
    root = Ogre.Root("", "", "")
    try:
        export_mesh(root, buffers)
    finally:
        # Release the mesh resources while the buffer manager is still alive.
        del root

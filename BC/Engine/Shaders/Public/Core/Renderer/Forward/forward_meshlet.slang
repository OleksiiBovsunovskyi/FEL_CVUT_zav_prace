module forward_meshlet;

import GPUTypes;
import mesh_vertex;
import draw_meshlets;
__exported import meshlet_geometry;

public struct ForwardMeshlet {
    Mesh     mesh;
    Meshlet  meshlet;
    float4x4 modelToWorld;
    float4x4 modelViewProj;
    float3x3 normalToWorld;
    uint     meshletId;
    /// xyz = centre in world space, w = radius.
    float4   meshletSphere;
    uint     positionBits;

    /**
     * @param frame frame the meshlet is drawn in
     * @param mesh mesh the meshlet belongs to
     * @param meshletIndex meshlet within mesh
     * @param instanceIndex instance the meshlet is drawn for
     * @param modelToWorld transform of the instance
     * @param meshletSphere xyz = centre in world space, w = radius.
     */
    public __init(GPUFrameData* frame, Mesh mesh, uint meshletIndex, uint instanceIndex,
                  float4x4 modelToWorld, float4 meshletSphere) {
        this.mesh          = mesh;
        this.meshlet       = mesh.meshlets[meshletIndex];
        this.modelToWorld  = modelToWorld;
        this.modelViewProj = mul(frame->camera.viewProj, modelToWorld);
        this.normalToWorld = normalMatrix(modelToWorld);
        this.meshletId     = meshletDebugId(meshletIndex, instanceIndex);
        this.meshletSphere = meshletSphere;
        const uint3 bits   = meshlet.positionBits();
        this.positionBits  = bits.x + bits.y + bits.z;
    }

    public uint vertexCount() { return meshlet.vertexCount; }
    public uint triangleCount() { return meshlet.triangleCount; }

    /// @param i vertex within the meshlet, 0..vertexCount()-1
    public MeshVertex vertex(uint i) {
        const UnpackedVertex unpacked = getMeshletVertex(mesh, meshlet, i);
        MeshVertex v;
        v.position      = mul(modelViewProj, float4(unpacked.position, 1.0));
        v.worldPosition = mul(modelToWorld, float4(unpacked.position, 1.0)).xyz;
        v.normal        = normalize(mul(normalToWorld, unpacked.normal));
        v.tangent       = float4(mul(float3x3(modelToWorld), unpacked.tangent.xyz), unpacked.tangent.w);
        v.texCoord      = unpacked.texCoord;
        v.materialIndex = mesh.material.value;
        v.meshletId     = meshletId;
        v.meshletSphere = meshletSphere;
        v.positionBits  = positionBits;
        return v;
    }

    /// @param i triangle within the meshlet, 0..triangleCount()-1
    public uint3 triangle(uint i) { return getMeshletTriangle(mesh, meshlet, i); }
}

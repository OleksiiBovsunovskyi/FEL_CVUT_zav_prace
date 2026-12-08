module debug_flags;

import GPUFrame;
import draw_meshlets;
import draw_meshlets_visibility_sphere;
import common_frag;

//Attributes of debug point
public struct DebugFlagsSurface {
    public float3 worldPosition;
    /// Unit interpolated vertex normal.
    public float3 vertexNormal;
    public float3 shadingNormal;
    public uint meshletId;
    /// Sphere the meshlet is culled by: xyz = centre, w = radius.
    public float4 meshletSphere;
    public uint positionBits;
};

public bool debugFlagsColor(GPUFrameData* frame, DebugFlagsSurface surface, out float4 color) {
    color = float4(0.0);
    const float shade = 0.4 + 0.6 * max(dot(surface.vertexNormal, LIGHT_DIRECTION), 0.0);

    // Green = 3 bits per vertex position, red = 48.
    if (frame->debugShowVertexPositionSize) {
        const float t = saturate((float(surface.positionBits) - 3.0) / 45.0);
        color = float4(lerp(float3(0.0, 1.0, 0.0), float3(1.0, 0.0, 0.0), t) * shade, 1.0);
        return true;
    }
    if (frame->debugShowMeshletSpheres) {
        color = float4(sphereTightness(surface.worldPosition, surface.meshletSphere), 1.0);
        return true;
    }
    if (frame->debugShowMeshlets) {
        color = float4(meshletColor(surface.meshletId) * shade, 1.0);
        return true;
    }
    if (frame->debugDrawNormals) {
        color = float4(surface.shadingNormal, 1.0);
        return true;
    }
    return false;
}

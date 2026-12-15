import GPUTypes;
import mesh_vertex;
import common_frag;
import debug_flags;
import meshlet_geometry;

[[vk::push_constant]] ConstantBuffer<GPUForwardMeshDrawPush> pc;

[shader("fragment")]
float4 fragMain(MeshVertex input) : SV_Target {
    const GPUMaterial material = pc.materials[input.materialIndex];
    const InterpolatedFloat2 uv = withQuadDerivatives(input.texCoord);

    const float4 albedo = sampleAlbedo(material, uv);
    if ((material.flags & MATERIAL_ALPHA_MASK) != 0 &&
        albedo.a < material.alphaThreshold)
        discard;

    const float3 normal = sampleNormal(material, uv, input.normal, input.tangent);
    DebugFlagsSurface debugSurface;
    debugSurface.worldPosition = input.worldPosition;
    debugSurface.vertexNormal  = normalize(input.normal);
    debugSurface.shadingNormal = normal;
    debugSurface.meshletId     = input.meshletId;
    debugSurface.meshletSphere = input.meshletSphere;
    debugSurface.positionBits  = input.positionBits;
    float4 debugColor;
    if (debugFlagsColor(pc.draw.frame, debugSurface, debugColor))
        return debugColor;

    const float3 view  = normalize(pc.draw.frame->camera.position.xyz - input.worldPosition);
    const float3 color = shadeBlinnPhong(material, uv, albedo.rgb, normal, view);
    return float4(color, albedo.a);
}

import GPUDeferredDrawPush;
import visibility_buffer_vertex;
import GPUDraw;
import meshlet_geometry;
import common_frag;
import debug_flags;
import draw_meshlets;
import SphereVisibilityTest;

[[vk_push_constant]] GPUDeferredDrawPush pc;
[[vk_binding(0, 0)]] Sampler2D<uint2> textures[];

/// Matches FullscreenVertex in deferred_mesh.slang.
struct FullscreenVertex {
    float4 position : SV_Position;
    /// (0,0) at the top-left of the screen, (1,1) at the bottom-right.
    float2 texCoord : TEXCOORD0;
};

[shader("fragment")]
float4 fragMain(FullscreenVertex input) : SV_Target
{
    uint w, h, levels;
    textures[pc.visibilityBufferSlot].GetDimensions(0, w, h, levels);
    int2 coord = int2(floor(input.texCoord * float2(w, h)));
    coord = clamp(coord, int2(0), int2(w - 1, h - 1));
    TriangleId prim = TriangleId.fromTexel(textures[pc.visibilityBufferSlot].Load(int3(coord,0)));
    if (!prim.isValid()) //Invalid visibility texture pixels are background, no triangles are there
        return float4(1, 0, 0, 0);
    //Here we have triangle, lets find its data
    GPUDrawData drawData = pc.drawData[prim.drawIndex];
    Mesh mesh = drawData.mesh[0];


    Array<float3, 3> triVertsPos = prim.getVerticesPossitions(pc.drawData);
    //Compute barycenters and derivatives with some magic
    TriangleBarycentrics bars =
        TriangleBarycentrics.fromVertices(triVertsPos,
                                      prim.getModelViewProjection(
                                                    pc.frame.camera.viewProj,
                                                    pc.drawData,
                                                    pc.instances),
                                       input.position.xy,float2(w,h));

    float3 interpolated_vertex_mesh_pos =
        bars.interpolate(triVertsPos[0].xyz,
            triVertsPos[1].xyz,
            triVertsPos[2].xyz);

    const float4x4 modelToWorld = pc.instances[drawData.instanceIndex].unpackTransform();

    Array<VertexAttributes, 3> triVertsAttributes = prim.getVerticesAttributes(pc.drawData);
    //We need to interpolate vertex uvs also
    InterpolatedFloat2 uv = bars.interpolateWithDerivatives(triVertsAttributes[0].texCoord, triVertsAttributes[1].texCoord, triVertsAttributes[2].texCoord);
    // And other vertex attributes, moved to world space
    float3 normal = normalize(mul(normalMatrix(modelToWorld),
        bars.interpolate(triVertsAttributes[0].normal.xyz, triVertsAttributes[1].normal.xyz, triVertsAttributes[2].normal.xyz)));
    float3 tangent_xyz = mul(float3x3(modelToWorld),
        bars.interpolate(triVertsAttributes[0].tangent.xyz, triVertsAttributes[1].tangent.xyz, triVertsAttributes[2].tangent.xyz));
        //w should be the same for each vert
    float4 tangent = float4(tangent_xyz, triVertsAttributes[0].tangent.w);

    //Now we can sample textures with interpolated uvs
    float4 albedo_tex = sampleAlbedo(pc.materials[mesh.material.value], uv);
    float3 normal_tex = sampleNormal(pc.materials[mesh.material.value], uv, normal, tangent);
    // Phong function samples ORM itself.
    // Phong also needs view direction to the surface.


    float4 interpolated_vertex_world_pos = mul(modelToWorld, float4(interpolated_vertex_mesh_pos, 1));

    const Meshlet meshlet = mesh.meshlets[prim.meshletIndex];
    const uint3 positionBits = meshlet.positionBits();
    DebugFlagsSurface debugSurface;
    debugSurface.worldPosition = interpolated_vertex_world_pos.xyz;
    debugSurface.vertexNormal  = normal;
    debugSurface.shadingNormal = normal_tex;
    debugSurface.meshletId     = meshletDebugId(prim.meshletIndex, drawData.instanceIndex);
    debugSurface.meshletSphere = worldSphere(modelToWorld, meshlet.unpackBoundingSphere(mesh.grid));
    debugSurface.positionBits  = positionBits.x + positionBits.y + positionBits.z;
    float4 debugColor;
    if (debugFlagsColor(pc.frame, debugSurface, debugColor))
        return debugColor;

    float3 view_direction = (normalize( pc.frame.camera.position.xyz - interpolated_vertex_world_pos.xyz ));


    float3 color = shadeBlinnPhong(pc.materials[mesh.material.value], uv,
    albedo_tex.xyz, normal_tex, view_direction);
    //we take alpha from the albedo alpha
    return float4(color, albedo_tex.w);
}
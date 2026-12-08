module draw_meshlets;

/**
 * @param meshletIndex meshlet within the draw's mesh
 * @param instanceIndex instance the meshlet is drawn for
 * @return id meshletColor() colours;
 */
public uint meshletDebugId(uint meshletIndex, uint instanceIndex) {
    return meshletIndex ^ (instanceIndex * 0x9E3779B9u);
}

/// Flat debug colour for a meshlet.
///
/// @param id value carried by MeshVertex::meshletId.
public float3 meshletColor(uint id) {
    // Wang hash; neighbouring ids land on unrelated colours.
    uint h = (id ^ 61u) ^ (id >> 16);
    h *= 9u;
    h ^= h >> 4;
    h *= 0x27d4eb2du;
    h ^= h >> 15;
    // The 0.25 floor keeps every channel out of near-black.
    return 0.25 + 0.75 * float3(h & 0xffu, (h >> 8) & 0xffu, (h >> 16) & 0xffu) / 255.0;
}

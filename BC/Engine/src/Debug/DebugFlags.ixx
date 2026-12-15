module;

#include "ReflectionMacros.h"

export module DebugFlags;

export struct CLASS() DebugFlags
{
    PROPERTY() bool showMeshlets           = false;
    PROPERTY() bool showMeshletSpheres     = false;
    PROPERTY() bool drawNormals            = false;
    PROPERTY() bool showVertexPositionSize = false;
};

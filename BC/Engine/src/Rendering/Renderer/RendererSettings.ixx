module;

export module RendererSettings;

/// Renderer path and culling choices, applied from the next recorded frame.
export struct RendererSettings
{
    bool bUseDeferred = false;
    bool bUseHiZOC    = false;
};

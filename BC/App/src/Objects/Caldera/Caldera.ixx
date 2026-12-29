module;
#include <string>
#include <utility>
#include <glm/glm.hpp>

#include "ReflectionMacros.h"

export module Caldera;
export import VkScene;
import RenderComponent;
import ModelLoader;

/// The Caldera map.
export class CLASS() Caldera : public Object {
public:
    /**
     * @param loader loader of the model;
     * @param modelPath .pmma to show, relative to the assets directory
     */
    explicit Caldera(ModelLoader& loader, std::string modelPath = {})
        : modelPath_(std::move(modelPath)), loader_(loader),
          render_(addComponent(RenderComponent(loader.loadModel(modelPath_)))) {}

private:
    friend ReflectionAccess;

    void onModelPathChanged() { render_.setMultiMesh(loader_.loadModel(modelPath_)); }

    /// Relative to the assets directory.
    PROPERTY(onModelPathChanged) std::string modelPath_;

    ModelLoader&     loader_;
    RenderComponent& render_;
};

module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <glm/glm.hpp>

#include "ReflectionMacros.h"

export module AssetScatter;
export import VkScene;
import RenderComponent;
import ModelLoader;
import MathUtil;
import Logger;

/**
 * Loads every .pmma in a directory whose file name starts with a prefix.
 * Spawns one Object per model on a golden-angle spiral disc around itself.
 */
export class CLASS() AssetScatter : public Object {
public:
    /**
     * @param loader loader the models are uploaded with
     * @param directory directory searched for .pmma files, without subdirectories
     * @param prefix file name prefix of the models to load
     */
    AssetScatter(ModelLoader& loader, const std::filesystem::path& directory, std::string_view prefix) {
        std::vector<std::filesystem::path> paths;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory)) {
            const std::filesystem::path& path = entry.path();
            if (entry.is_regular_file() && path.extension() == PMMA_EXTENSION &&
                path.filename().string().starts_with(prefix))
                paths.push_back(path);
        }
        std::ranges::sort(paths);

        meshes_.reserve(paths.size());
        for (const std::filesystem::path& path : paths) {
            std::shared_ptr<MultiMesh> mesh = loader.loadModel(path);
            if (!mesh) {
                logWarning("AssetScatter: failed to load " + path.string());
                continue;
            }
            meshes_.push_back(std::move(mesh));
        }
        logMessage(makeString("AssetScatter: loaded ", meshes_.size(), " of ", paths.size(), " models with prefix ",
                              std::string(prefix)));
    }

    /**
     * Spawns one Object per loaded model and places them on the disc.
     * @note The scatter has to be in a Scene already.
     */
    void spawnAssets() {
        assets_.reserve(assets_.size() + meshes_.size());
        for (std::shared_ptr<MultiMesh>& mesh : meshes_) {
            auto asset = std::make_unique<Object>();
            asset->addComponent(RenderComponent(std::move(mesh)));
            assets_.push_back(getScene()->addObject(std::move(asset)).getHandle());
        }
        meshes_.clear();
        placeAssets();
    }

    void onTick(float) {
        if (radius != placedRadius_ || getTransform().position != placedCentre_) placeAssets();
    }

    /// Radius of the disc the assets are spread over.
    PROPERTY() float radius = 5.0f;

private:
    void placeAssets() {
        placedRadius_ = radius;
        placedCentre_ = getTransform().position;
        if (assets_.empty()) return;

        const float spacing = radius / std::sqrt(static_cast<float>(assets_.size()));
        for (std::size_t i = 0; i < assets_.size(); ++i) {
            Object* asset = getScene()->getObject(assets_[i]);
            if (!asset) continue;
            const glm::vec2 offset = goldenSpiralPoint(i, spacing);
            Transform transform    = asset->getTransform();
            transform.position     = placedCentre_ + glm::vec3{offset.x, 0.0f, offset.y};
            asset->setTransform(transform);
        }
    }

    /// Loaded models waiting for AssetScatter::spawnAssets().
    std::vector<std::shared_ptr<MultiMesh>> meshes_;
    std::vector<ObjectHandle>               assets_;
    float                                   placedRadius_ = 0.0f;
    glm::vec3                               placedCentre_{0.0f};
};

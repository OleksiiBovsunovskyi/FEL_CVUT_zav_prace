module;
#include <cstdint>
#include <filesystem>
#include <vector>

export module Level;

export import Reflection;
import ModelLoader;

/**
 * Manages level, and objects saved, with their PROPERTY field falue at the moment of save
 *
 * {"version","objects":[{"type","name","properties":{name:value}}]}
 */
export class Level {
public:
    static constexpr int32_t FORMAT_VERSION = 1;

    /**
     * @param scene Scene the Objects live in;
     * @param loader loader the created Objects get;
     */
    Level(Scene& scene, ModelLoader& loader) : scene_(scene), loader_(loader) {}

    Level(const Level&)            = delete;
    Level& operator=(const Level&) = delete;

    /// Adds an Object already in the Scene to the level.
    void addObject(ObjectHandle object);

    /**
     * Writes the level's Objects to the save file, creating directories if missing.
     * @param file level file to replace
     * @return false when the file could not be written;
     */
    bool save(const std::filesystem::path& file);

    /**
     * Adds the Objects of a level file to the Scene and to the level.
     * @param file level file to read
     * @return false when the file is invalid or an Object could not be created;
     * @note Must be called outside Scene::tick() and Scene::input().
     */
    bool load(const std::filesystem::path& file);

private:
    Scene&                    scene_;
    ModelLoader&              loader_;
    /// Objects of the level; may hold handles of removed Objects.
    std::vector<ObjectHandle> objects_;
};

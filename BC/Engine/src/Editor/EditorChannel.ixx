module;
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <typeindex>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

export module Editor;

export import Reflection;
export import Level;

/// Id the host gives an editor function call;
export struct EditorRequestId {
    uint64_t value = 0;
};

/**
 * Requests from an editor UI on reflected Objects and level files.
 * Requests are taken from any thread and applied by applyPending() on the thread owning the Scene.
 * Requests naming a removed Object are dropped with a warning.
 */
export class EditorChannel {
public:
    /**
     * Replies to the editor UI, called on the thread that calls applyPending().
     * An empty handler drops its replies.
     */
    struct Handlers {
        /**
         * Reflected Objects and their types:
         * {"revision","types":[{"name","functions":[{"name","result"?}]}],
         *  "objects":[{"slot","generation","name","type"}]}
         */
        std::function<void(const std::string& json)> onObjects;
        /**
         * Property values of one Object:
         * {"slot","generation","properties":[{"name","kind","value","enumerators"?}]}
         * A Vec3 value is [x,y,z]; a Quat value is [x,y,z,w].
         */
        std::function<void(const std::string& json)> onProperties;
        /**
         * Result of an editor function call:
         * {"function","type","fields":[{"name","kind","value"}]}; {"function"} for void; {"function","error"} on failure.
         */
        std::function<void(EditorRequestId requestId, const std::string& json)> onCallResult;
        /// Outcome of saving the level to file.
        std::function<void(const std::filesystem::path& file, bool succeeded)> onLevelSaved;
    };

    explicit EditorChannel(Handlers handlers) : handlers_(std::move(handlers)) {}

    EditorChannel(const EditorChannel&)            = delete;
    EditorChannel& operator=(const EditorChannel&) = delete;

    /**
     * Requests the reflected Objects.
     * @param known revision of the last delivered Objects, 0 for none
     * @note Nothing is delivered if known revisions are latest.
     */
    void requestObjects(ObjectsRevision known);

    /// Requests the property values of object, delivered to Handlers::onProperties.
    void requestProperties(ObjectHandle object);

    /**
     * @param object Object to change
     * @param property property name
     * @param value new value, of the property's kind
     */
    void requestSetProperty(ObjectHandle object, std::string property, PropertyValue value);

    /**
     * @param object Object to call the function on
     * @param function editor function name
     * @param requestId id the result is delivered with to Handlers::onCallResult
     */
    void requestCall(ObjectHandle object, std::string function, EditorRequestId requestId);

    /// @param name new name; see Scene::setObjectName()
    void requestRename(ObjectHandle object, std::string name);

    /// See Level::save(). The outcome is delivered to Handlers::onLevelSaved.
    void requestSaveLevel(std::filesystem::path file);

    /**
     * Applies the changes, calls, renames and saves requested since the last call, in order.
     * Then delivers the requested Objects and properties, each once.
     * @param scene Scene the request handles refer to
     * @param level level the save requests write
     * @note May be called only on the thread owning scene, outside Scene::tick() and Scene::input().
     */
    void applyPending(Scene& scene, Level& level);

private:
    struct SetPropertyRequest {
        ObjectHandle  object;
        std::string   property;
        PropertyValue value;
    };
    struct CallRequest {
        ObjectHandle    object;
        std::string     function;
        EditorRequestId requestId;
    };
    struct RenameRequest {
        ObjectHandle object;
        std::string  name;
    };
    struct SaveLevelRequest {
        std::filesystem::path file;
    };
    using ObjectRequest = std::variant<SetPropertyRequest, CallRequest, RenameRequest>;
    using Request       = std::variant<ObjectRequest, SaveLevelRequest>;

    struct PendingRequests {
        std::vector<Request>           requests;
        std::optional<ObjectsRevision> knownObjects;
        /// Without duplicates.
        std::vector<ObjectHandle>      properties;
    };

    void addRequest(Request request);
    void apply(Scene& scene, const SetPropertyRequest& request) const;
    void apply(Scene& scene, const CallRequest& request) const;
    void apply(Scene& scene, const RenameRequest& request) const;
    void apply(Level& level, const SaveLevelRequest& request) const;

    /// Names the unnamed reflected Objects after their type, then delivers every reflected Object.
    void sendObjects(Scene& scene);
    void sendProperties(const Scene& scene, ObjectHandle handle) const;
    /// Logs, once per type, that Objects of that type are missing from the editor.
    void reportUnreflected(const Object& object);

    Handlers                            handlers_;
    std::unordered_set<std::type_index> reportedTypes_;

    std::mutex      mutex_;
    PendingRequests pending_;
};

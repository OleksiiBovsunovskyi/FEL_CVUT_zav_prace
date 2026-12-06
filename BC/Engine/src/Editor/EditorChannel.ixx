module;
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <variant>
#include <vector>

export module Editor;

export import Reflection;

/// Id the host gives an editor function call;
export struct EditorRequestId {
    uint64_t value = 0;
};

/**
 * Requests from an editor UI on reflected Objects.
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
         * Reflected Objects with their property values:
         * {"objects":[{"slot","generation","name","type","properties":[{"name","kind","value","enumerators"?}],
         *              "functions":[{"name","result"?}]}]}
         */
        std::function<void(const std::string& json)> onSnapshot;
        /**
         * Result of an editor function call:
         * {"function","type","fields":[{"name","kind","value"}]}; {"function"} for void; {"function","error"} on failure.
         */
        std::function<void(EditorRequestId requestId, const std::string& json)> onCallResult;
    };

    explicit EditorChannel(Handlers handlers) : handlers_(std::move(handlers)) {}

    EditorChannel(const EditorChannel&)            = delete;
    EditorChannel& operator=(const EditorChannel&) = delete;

    /// Requests a snapshot of every reflected Object, delivered to Handlers::onSnapshot.
    void requestSnapshot();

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

    /**
     * Applies the requests made since the last call, in order.
     * @param scene Scene the request handles refer to
     * @note May be called only on the thread owning scene, outside Scene::tick() and Scene::input().
     */
    void applyPending(Scene& scene);

private:
    struct SnapshotRequest {};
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
    using Request = std::variant<SnapshotRequest, SetPropertyRequest, CallRequest, RenameRequest>;

    void addRequest(Request request);
    void apply(Scene& scene, const SnapshotRequest& request) const;
    void apply(Scene& scene, const SetPropertyRequest& request) const;
    void apply(Scene& scene, const CallRequest& request) const;
    void apply(Scene& scene, const RenameRequest& request) const;

    Handlers handlers_;

    std::mutex           mutex_;
    std::vector<Request> pending_;
};

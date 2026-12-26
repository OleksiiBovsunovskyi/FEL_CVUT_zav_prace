module;
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

export module VkScene;

import Logger;
export import :Transformable;
export import :Subscribers;
export import :EventCapable;
export import :Event;
export import :Component;
export import :Object;
export import :CameraComponent;
export import DrawList;

/**
 * Version of the set of Objects in a Scene and of their names.
 * A new Scene starts at 0; each added, removed or renamed Object increases it.
 */
export struct ObjectsRevision {
    uint64_t value = 0;

    friend constexpr bool operator==(ObjectsRevision, ObjectsRevision) = default;
};

/**
 * Everything placed in the world, the list of what wants drawing, and which
 * camera is looking.
 *
 * Owns the Objects; owns the DrawList only because it is the one place every
 * Object can reach. 
 */
export class Scene {
public:
    /**
     * Takes ownership of a built Object and attaches its components. 
     *
     * @return a reference of the type handed in
     */
    template <typename T>
    T& addObject(std::unique_ptr<T> object) {
        T& stored      = *object;
        stored.handle_ = storeObject(std::move(object));
        subscriptions_.subscribe(stored);
        stored.onAddedToScene(*this);
        return stored;
    }

    /**
     * Destroys an Object with its components.
     * @param handle Object to remove
     * @return false when handle names no live Object
     */
    bool removeObject(ObjectHandle handle);

    /// @return the live Object handle names, or null when it was removed.
    [[nodiscard]] Object* getObject(ObjectHandle handle) const;

    void clearObjects();

    /**
     * Calls visit(Object&) for every live Object, in slot order.
     * @note visit must not add or remove Objects.
     */
    template <std::invocable<Object&> Visit>
    void forEachObject(Visit&& visit) const {
        for (const ObjectSlot& slot : slots_)
            if (slot.object) visit(*slot.object);
    }

    /**
     * Names an Object; names are unique per Scene.
     * A taken name gets a number suffix no Object holds: Lamp, Lamp_1, Lamp_2;
     * @param handle Object to name
     * @param name requested name; empty removes the Object's name
     * @return the name stored, empty when handle names no live Object
     */
    std::string_view setObjectName(ObjectHandle handle, std::string_view name);

    /// @return the Object's name, empty when it has none or handle names no live Object.
    [[nodiscard]] std::string_view getObjectName(ObjectHandle handle) const;

    /// @return the named Object's handle, or an invalid handle when no Object has that name.
    [[nodiscard]] ObjectHandle findObject(std::string_view name) const;

    /**
     * Broadcasts a tick event to everyone that subscribed 
     * @param deltaSeconds time since the last tick event, in seconds.
     */
    void tick(float deltaSeconds);

    /**
     * Broadcasts one input transition to everyone that subscribed
     * @param event the key transition or mouse-axis delta that arrived.
     */
    void input(const InputEventData& event);

    [[nodiscard]] std::size_t getObjectsCount() const { return liveObjectCount_; }
    [[nodiscard]] bool isEmpty() const { return liveObjectCount_ == 0; }
    [[nodiscard]] ObjectsRevision getObjectsRevision() const { return objectsRevision_; }

    /// What the components registered themselves in.
    [[nodiscard]] DrawList& getDrawList() { return drawList_; }
    [[nodiscard]] const DrawList& getDrawList() const { return drawList_; }

    
    [[nodiscard]] CameraComponent* getActiveCamera() const { return activeCamera_; }
    void setActiveCamera(CameraComponent* camera) { activeCamera_ = camera; }

    /**
     * Tries to create object of Type T and adds it to the scene.
     * @tparam T Object class to create
     * @tparam Args types of arguments object constructor takes
     * @param args arguments object's constructor take
     * @return ObjectHandle corresponding to the object
     */
    template <typename T, typename... Args>
        requires std::derived_from<T, Object> &&
                 std::constructible_from<T, Args...>
    [[nodiscard]] T& CreateObjectInScene(Args&&... args) {
        std::unique_ptr<T> object;
        try {
            object = std::make_unique<T>(std::forward<Args>(args)...);
        }
        catch (const std::bad_alloc&) {
            logError(makeString("Failed to allocate ", typeid(T).name()));
            throw;
        }
        T& obj = addObject<T>(std::move(object));
        return obj;
    }
private:
    /// Objects hand their pending subscriptions over on joining.
    friend class Object;

    /* Declared first, so it is destroyed last: the components unregister from
     * it while their Objects die, and a DrawList that went first would be
     * written to after its lifetime ended. */
    DrawList drawList_;

    struct ObjectSlot {
        std::unique_ptr<Object> object;
        uint32_t                generation = 0;
    };

    /**
     * Puts object in a free slot, or a new one.
     * @param object Object to own
     * @return handle of the slot it went into
     */
    ObjectHandle storeObject(std::unique_ptr<Object> object);

    /**
     * Unsubscribes, destroys and frees the Object in slot.
     * @param slot occupied slot index
     * @note broadcast() must not be running.
     */
    void destroyObject(ObjectSlotIndex slot);

    /// Destroys the Objects removeObject() was given during a broadcast.
    void destroyPendingRemovals();

    /// Removes the name of the Object in slot, if it has one.
    void forgetName(ObjectSlotIndex slot);

    /// @return name, or name with an _N suffix no Object holds.
    [[nodiscard]] std::string freeName(std::string_view name);

    struct NameHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view name) const { return std::hash<std::string_view>{}(name); }
    };

    std::vector<ObjectSlot>      slots_;
    std::vector<ObjectSlotIndex> freeSlots_;
    /// Removed during a broadcast, destroyed once it returns.
    std::vector<ObjectHandle>    pendingRemovals_;
    std::size_t                  liveObjectCount_ = 0;
    ObjectsRevision              objectsRevision_{};
    /// Broadcasts in progress; tick() and input() can nest through a handler.
    uint32_t                     broadcastDepth_  = 0;

    /// Names of the named Objects only.
    std::unordered_map<ObjectSlotIndex, std::string> names_;
    std::unordered_map<std::string, ObjectSlotIndex, NameHash, std::equal_to<>> slotsByName_;
    /// Next suffix to try, by name without its suffix.
    std::unordered_map<std::string, uint32_t, NameHash, std::equal_to<>> nextNameSuffix_;

    CameraComponent* activeCamera_ = nullptr;

    AllEventSubscriptions subscriptions_;
};

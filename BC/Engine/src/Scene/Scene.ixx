module;
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

export module VkScene;

export import :Transformable;
export import :Subscribers;
export import :EventCapable;
export import :Event;
export import :Component;
export import :Object;
export import :CameraComponent;
export import DrawList;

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

    /// What the components registered themselves in.
    [[nodiscard]] DrawList& getDrawList() { return drawList_; }
    [[nodiscard]] const DrawList& getDrawList() const { return drawList_; }

    
    [[nodiscard]] CameraComponent* getActiveCamera() const { return activeCamera_; }
    void setActiveCamera(CameraComponent* camera) { activeCamera_ = camera; }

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

    std::vector<ObjectSlot>      slots_;
    std::vector<ObjectSlotIndex> freeSlots_;
    /// Removed during a broadcast, destroyed once it returns.
    std::vector<ObjectHandle>    pendingRemovals_;
    std::size_t                  liveObjectCount_ = 0;
    /// Broadcasts in progress; tick() and input() can nest through a handler.
    uint32_t                     broadcastDepth_  = 0;

    CameraComponent* activeCamera_ = nullptr;

    AllEventSubscriptions subscriptions_;
};

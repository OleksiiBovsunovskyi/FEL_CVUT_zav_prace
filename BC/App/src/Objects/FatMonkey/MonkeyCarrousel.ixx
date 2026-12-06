module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

export module MonkeyCarrousel;
export import VkScene;
import FatMonkey;
import MultiMesh;

export class MonkeyCarrousel : public Object {
public:
    /**
     * @param spacing distance between neighboring monkeys
     * @param mesh mesh every monkey renders
     * @param maxMonkeys most monkeys at once
     * @param changeInterval seconds between random spawns or removals
     */
    MonkeyCarrousel(float spacing, std::shared_ptr<MultiMesh> mesh, std::size_t maxMonkeys,
                    float changeInterval)
        : mesh_(std::move(mesh)), maxMonkeys_(maxMonkeys), spacing_(spacing),
          changeInterval_(changeInterval), random_(std::random_device{}()) {}

    /**
     * Spawns count monkeys, up to maxMonkeys in total.
     * @param count monkeys to spawn
     * @note The carousel has to be in a Scene already.
     */
    void spawnMonkeys(std::size_t count) {
        monkeys_.reserve(std::min(monkeys_.size() + count, maxMonkeys_));
        for (std::size_t i = 0; i < count && monkeys_.size() < maxMonkeys_; ++i) spawnMonkey();
        placeMonkeys();
    }

    void onTick(float deltaSeconds) {
        sinceChange_ += deltaSeconds;
        if (sinceChange_ >= changeInterval_) {
            sinceChange_ = 0.0f;
            changeMonkeyCount();
        }

        angle_ += glm::radians(30.0f) * deltaSeconds;
        placeMonkeys();
    }

private:
    void spawnMonkey() {
        auto monkey = std::make_unique<FatMonkey>(mesh_);
        monkeys_.push_back(getScene()->addObject(std::move(monkey)).getHandle());
    }

    /// Spawns or removes one random monkey; always spawns at 0 and always removes at maxMonkeys_.
    void changeMonkeyCount() {
        const bool spawn = monkeys_.empty() ||
                           (monkeys_.size() < maxMonkeys_ && std::bernoulli_distribution{0.5}(random_));
        if (spawn) {
            spawnMonkey();
            return;
        }

        std::uniform_int_distribution<std::size_t> pick(0, monkeys_.size() - 1);
        const std::size_t removed = pick(random_);
        getScene()->removeObject(monkeys_[removed]);
        monkeys_[removed] = monkeys_.back();
        monkeys_.pop_back();
    }

    void placeMonkeys() {
        const glm::vec3 centre = getTransform().position;
        const float goldenAngle = glm::pi<float>() * (3.0f - std::sqrt(5.0f));

        for (std::size_t i = 0; i < monkeys_.size(); ++i) {
            Object* monkey = getScene()->getObject(monkeys_[i]);
            if (!monkey) continue;
            const float index  = static_cast<float>(i);
            const float a      = angle_ + goldenAngle * index;
            const float radius = spacing_ * std::sqrt(index);
            Transform transform = monkey->getTransform();
            transform.position  = centre + radius * glm::vec3{std::cos(a), 0.0f, std::sin(a)};
            monkey->setTransform(transform);
        }
    }

    std::shared_ptr<MultiMesh> mesh_;
    std::vector<ObjectHandle>  monkeys_;
    std::size_t                maxMonkeys_;
    float                      spacing_;
    /// Spin angle of the whole disc, in radians.
    float                      angle_ = 0.0f;
    float                      changeInterval_;
    /// Seconds since the last spawn or removal.
    float                      sinceChange_ = 0.0f;
    std::mt19937               random_;
};
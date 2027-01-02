// HummingbirdSRC - Entity Component System
#pragma once
#include "Math.hpp"
#include "../renderer/Types.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hb {
namespace ECS {

using Entity = uint32_t;
constexpr Entity kNullEntity = 0;

// Common components ---------------------------------------------------------

struct TransformComponent {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotation{0.0f, 0.0f, 0.0f}; // radians (pitch, yaw, roll order YXZ)
    Vec3 scale{1.0f, 1.0f, 1.0f};

    Mat4 Matrix() const {
        Mat4 t = Mat4::Translation(position);
        Mat4 r = Mat4::RotationY(rotation.y) * Mat4::RotationX(rotation.x) * Mat4::RotationZ(rotation.z);
        Mat4 s = Mat4::Scale(scale);
        return t * r * s;
    }
};

struct VelocityComponent {
    Vec3 linear{0.0f, 0.0f, 0.0f};
    float yawRate = 0.0f;
};

struct RenderComponent {
    const Mesh* mesh = nullptr;
    const Material* material = nullptr;
    bool castShadow = true;
    bool receiveShadow = true;
    bool visible = true;
};

struct InteractableComponent {
    float radius = 1.6f;
    float maxDistance = 3.8f;
    bool enabled = true;
    std::string prompt = "TALK";
};

struct AudioEmitterComponent {
    Vec3 position{0.0f, 0.0f, 0.0f};
    float refDistance = 1.5f;
    float maxDistance = 28.0f;
    float volume = 0.6f;
    std::string event;
};

// Registry ------------------------------------------------------------------

class Registry {
public:
    Entity CreateEntity() {
        Entity e = nextId_++;
        alive_.insert(e);
        return e;
    }

    bool IsAlive(Entity e) const { return alive_.find(e) != alive_.end(); }

    std::size_t EntityCount() const { return alive_.size(); }

    void DestroyEntity(Entity e) {
        if (!IsAlive(e)) return;
        for (auto& kv : pools_) kv.second->Remove(e);
        alive_.erase(e);
    }

    template <typename T>
    T& Add(Entity e, const T& value = T()) {
        if (!IsAlive(e)) e = CreateEntity();
        Pool<T>& pool = GetPool<T>();
        auto it = pool.data.find(e);
        if (it == pool.data.end()) {
            return pool.data.emplace(e, value).first->second;
        }
        it->second = value;
        return it->second;
    }

    template <typename T>
    T* Get(Entity e) {
        if (!IsAlive(e)) return nullptr;
        Pool<T>* pool = FindPool<T>();
        if (!pool) return nullptr;
        auto it = pool->data.find(e);
        return it == pool->data.end() ? nullptr : &it->second;
    }

    template <typename T>
    const T* Get(Entity e) const {
        if (!IsAlive(e)) return nullptr;
        const Pool<T>* pool = FindPool<T>();
        if (!pool) return nullptr;
        auto it = pool->data.find(e);
        return it == pool->data.end() ? nullptr : &it->second;
    }

    template <typename T>
    bool Has(Entity e) const {
        return Get<T>(e) != nullptr;
    }

    template <typename T>
    void Remove(Entity e) {
        if (Pool<T>* pool = FindPool<T>()) pool->data.erase(e);
    }

    // Returns all entities that own every listed component type.
    template <typename... Ts>
    std::vector<Entity> Query() const {
        std::vector<Entity> result;
        Each<Ts...>([&result](Entity e, Ts&...) { result.push_back(e); });
        return result;
    }

    // Calls fn(entity, comp1, comp2, ...) for every matching entity.
    template <typename... Ts, typename Fn>
    void Each(Fn&& fn) {
        for (Entity e : alive_) {
            if ((... && Has<Ts>(e))) {
                fn(e, *Get<Ts>(e)...);
            }
        }
    }

    template <typename... Ts, typename Fn>
    void Each(Fn&& fn) const {
        for (Entity e : alive_) {
            if ((... && Has<Ts>(e))) {
                fn(e, *Get<Ts>(e)...);
            }
        }
    }

    template <typename... Ts>
    std::size_t Count() const {
        std::size_t n = 0;
        Each<Ts...>([&n](Entity, Ts&...) { ++n; });
        return n;
    }

    void Clear() {
        pools_.clear();
        alive_.clear();
        nextId_ = 1;
    }

private:
    struct PoolBase {
        virtual ~PoolBase() = default;
        virtual void Remove(Entity e) = 0;
    };

    template <typename T>
    struct Pool : PoolBase {
        std::unordered_map<Entity, T> data;
        void Remove(Entity e) override { data.erase(e); }
    };

    template <typename T>
    Pool<T>& GetPool() {
        std::type_index key(typeid(T));
        auto it = pools_.find(key);
        if (it == pools_.end()) {
            auto pool = std::make_unique<Pool<T>>();
            Pool<T>* raw = pool.get();
            pools_.emplace(key, std::move(pool));
            return *raw;
        }
        return *static_cast<Pool<T>*>(it->second.get());
    }

    template <typename T>
    Pool<T>* FindPool() {
        auto it = pools_.find(std::type_index(typeid(T)));
        return it == pools_.end() ? nullptr : static_cast<Pool<T>*>(it->second.get());
    }

    template <typename T>
    const Pool<T>* FindPool() const {
        auto it = pools_.find(std::type_index(typeid(T)));
        return it == pools_.end() ? nullptr : static_cast<const Pool<T>*>(it->second.get());
    }

    std::unordered_map<std::type_index, std::unique_ptr<PoolBase>> pools_;
    std::unordered_set<Entity> alive_;
    Entity nextId_ = 1;
};

} // namespace ECS
} // namespace hb

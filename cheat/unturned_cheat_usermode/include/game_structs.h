#pragma once
#include <DirectXMath.h>
#include <vector>

using namespace DirectX;

struct Vector3 {
    float x, y, z;
    
    Vector3() : x(0), y(0), z(0) {}
    Vector3(float _x, float _y, float _z) : x(_x), y(_y), z(_z) {}
    
    float Distance(const Vector3& other) const {
        float dx = x - other.x;
        float dy = y - other.y;
        float dz = z - other.z;
        return sqrtf(dx*dx + dy*dy + dz*dz);
    }
    
    Vector3 operator-(const Vector3& other) const {
        return Vector3(x - other.x, y - other.y, z - other.z);
    }
    
    Vector3 operator+(const Vector3& other) const {
        return Vector3(x + other.x, y + other.y, z + other.z);
    }
    
    Vector3 operator*(float scalar) const {
        return Vector3(x * scalar, y * scalar, z * scalar);
    }
};

struct Vector2 {
    float x, y;
    
    Vector2() : x(0), y(0) {}
    Vector2(float _x, float _y) : x(_x), y(_y) {}
    
    float Distance(const Vector2& other) const {
        float dx = x - other.x;
        float dy = y - other.y;
        return sqrtf(dx*dx + dy*dy);
    }
};

enum class EntityType {
    PLAYER = 0,
    ITEM = 1,
    VEHICLE = 2,
    CHEST = 3,
    ANIMAL = 4,
    UNKNOWN = 99
};

enum class ItemRarity {
    COMMON = 0,
    UNCOMMON = 1,
    RARE = 2,
    EPIC = 3,
    LEGENDARY = 4,
    MYTHIC = 5
};

enum class BoneIndex {
    HEAD = 0,
    NECK = 1,
    CHEST = 2,
    SPINE = 3,
    PELVIS = 4,
    LEFT_SHOULDER = 5,
    LEFT_ELBOW = 6,
    LEFT_HAND = 7,
    RIGHT_SHOULDER = 8,
    RIGHT_ELBOW = 9,
    RIGHT_HAND = 10,
    LEFT_HIP = 11,
    LEFT_KNEE = 12,
    LEFT_FOOT = 13,
    RIGHT_HIP = 14,
    RIGHT_KNEE = 15,
    RIGHT_FOOT = 16
};

struct Bone {
    Vector3 position;
    int parent;
};

struct Weapon {
    uintptr_t address;
    float damage;
    float recoil;
    float spread;
};

struct Item {
    uintptr_t address;
    ItemRarity rarity;
    int stackSize;
};

struct Entity {
    uintptr_t address;
    EntityType type;
    Vector3 position;
    uintptr_t itemPtr;
    
    bool isValid() const { return address != 0; }
};

struct Player {
    uintptr_t address;
    Vector3 position;
    float health;
    float maxHealth;
    bool isAlive;
    char name[64];
    int team;
    bool isLocal;
    std::vector<Bone> bones;
    uintptr_t weaponPtr;
    
    bool isValid() const { return address != 0 && isAlive; }
    float healthPercent() const { return maxHealth > 0 ? (health / maxHealth) : 0.0f; }
};

struct ViewMatrix {
    float matrix[16];
};


bool WorldToScreen(const Vector3& world, Vector2& screen, const ViewMatrix& viewMatrix, int screenWidth, int screenHeight);


float GetDistance2D(const Vector2& a, const Vector2& b);
float GetDistance3D(const Vector3& a, const Vector3& b);
Vector3 CalcAngle(const Vector3& src, const Vector3& dst);

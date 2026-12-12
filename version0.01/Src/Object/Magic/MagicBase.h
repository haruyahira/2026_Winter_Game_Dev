#pragma once
#include <cstdint>

#include "Object/ActorBase.h"

class MagicBase : public ActorBase
{
public:
    MagicBase(void);
    virtual ~MagicBase(void);

    virtual void Update(void) = 0;
    virtual void Draw(void) = 0;

    virtual void Fire(const Transform& spawnTransform, VECTOR dir);
    virtual void OnHit(void) { Destroy(); }

    void SetRemote(bool isRemote) { isRemote_ = isRemote; }
    bool IsRemote(void) const { return isRemote_; }

    void SetOwnerToken(uint32_t token) { ownerToken_ = token; }
    uint32_t GetOwnerToken(void) const { return ownerToken_; }

    int GetDamage(void) const { return damage_; }
    float GetCollisionRadius(void) const { return collisionRadius_; }
    bool IsAlive(void) const { return isAlive_; }
    virtual bool CanHit(void) const { return isAlive_; }
    virtual void Destroy(void) { isAlive_ = false; }

protected:
    int damage_;
    float speed_;
    float collisionRadius_;
    bool isAlive_;
    bool isRemote_;
    uint32_t ownerToken_ = 0;
};
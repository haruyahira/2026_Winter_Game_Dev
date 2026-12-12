#include "ActorBase.h"

#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"

ActorBase::ActorBase(void)
	: resMng_(ResourceManager::GetInstance()),

	scnMng_(SceneManager::GetInstance())
{
}

ActorBase::~ActorBase(void)
{
}

const Transform& ActorBase::GetTransform(void) const
{
	return transform_;
}

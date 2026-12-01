#include <DxLib.h>
#include "../Application.h"
#include "Resource.h"
#include "ResourceManager.h"

ResourceManager* ResourceManager::instance_ = nullptr;

void ResourceManager::CreateInstance(void)
{
	if (instance_ == nullptr)
	{
		instance_ = new ResourceManager();
	}
	instance_->Init();
}

ResourceManager& ResourceManager::GetInstance(void)
{
	return *instance_;
}

void ResourceManager::Init(void)
{
	using RES = Resource;
	using RES_T = RES::TYPE;
	static std::string PATH_IMG = Application::PATH_IMAGE;
	static std::string PATH_MDL = Application::PATH_MODEL;
	static std::string PATH_EFF = Application::PATH_EFFECT;
	static std::string PATH_MGC = Application::PATH_MAGIC;
	static std::string PATH_WAP = Application::PATH_WEAPON;

	std::unique_ptr<Resource> res;

	// タイトル画像
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "Title.png");
	resourcesMap_.emplace(SRC::TITLE, std::move(res));

	// PushSpace
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "PushSpace.png");
	resourcesMap_.emplace(SRC::PUSH_SPACE, std::move(res));

	// 吹き出し
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "SpeechBalloon.png");
	resourcesMap_.emplace(SRC::SPEECH_BALLOON, std::move(res));
	
	// プレイヤー
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Player/Player.mv1");
	resourcesMap_.emplace(SRC::PLAYER, std::move(res));

	// プレイヤー影
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "Shadow.png");
	resourcesMap_.emplace(SRC::PLAYER_SHADOW, std::move(res));

	// スカイドーム
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "SkyDome/SkyDome.mv1");
	resourcesMap_.emplace(SRC::SKY_DOME, std::move(res));

	// ステージ
	// 道中のステージ
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Stage/Stage.mv1");
	resourcesMap_.emplace(SRC::MAIN_PLANET, std::move(res));
	// ボスステージ
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Stage/BossStage.mv1");
	resourcesMap_.emplace(SRC::BOSS_STAGE, std::move(res));

	// トゥーン用マップテクスチャ
	res = std::make_unique<RES>(RES_T::IMG, PATH_MDL + "Player/ToonMap.png");
	resourcesMap_.emplace(SRC::TEX_TOON, std::move(res));

	// デストロイヤー
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Destroyer/Destroyer.mv1");
	resourcesMap_.emplace(SRC::DESTROYER, std::move(res));
	
	// ケンタウロス
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Centaur/KariEnemy.mv1");
	resourcesMap_.emplace(SRC::BOSS_ENEMY, std::move(res));

	// 骸骨オブジェクト
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Skull/Skull.mv1");
	resourcesMap_.emplace(SRC::SKULL, std::move(res));

	// 魔法
	// ファイアボール
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MGC + "Fireball/Fireball.mv1");
	resourcesMap_.emplace(SRC::FIREBALL, std::move(res));
	// ゾルトラーク
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MGC + "z.mv1");
	resourcesMap_.emplace(SRC::ZOLTRAAK, std::move(res));
	// 武器
	// マジック武器
	res = std::make_unique<RES>(RES_T::MODEL, PATH_WAP + "MagicStaff.mv1");
	resourcesMap_.emplace(SRC::MAGIC_STAFF, std::move(res));
}

void ResourceManager::Release(void)
{
	for (auto& p : loadedMap_)
	{
		p.second.Release();
	}

	loadedMap_.clear();
}

void ResourceManager::Destroy(void)
{
	Release();
	resourcesMap_.clear();
	delete instance_;
}

const Resource& ResourceManager::Load(SRC src)
{
	Resource& res = _Load(src);
	if (res.type_ == Resource::TYPE::NONE)
	{
		return dummy_;
	}
	return res;
}

int ResourceManager::LoadModelDuplicate(SRC src)
{
	Resource& res = _Load(src);
	if (res.type_ == Resource::TYPE::NONE)
	{
		return -1;
	}

	int duId = MV1DuplicateModel(res.handleId_);
	res.duplicateModelIds_.push_back(duId);

	return duId;
}

ResourceManager::ResourceManager(void)
{
}

Resource& ResourceManager::_Load(SRC src)
{
	// ロード済みチェック
	const auto& lPair = loadedMap_.find(src);
	if (lPair != loadedMap_.end())
	{
		return lPair->second;
	}

	// リソース登録チェック
	const auto& rPair = resourcesMap_.find(src);
	if (rPair == resourcesMap_.end())
	{
		// 登録されていない
		return dummy_;
	}

	// ロード処理
	rPair->second->Load();

	// 念のためコピーコンストラクタ
	loadedMap_.emplace(src, *rPair->second);

	return *rPair->second;
}

#include "NetworkManager.h"

#include <cstring>
#include <random>

using namespace RealtimeCore::Matchmaking;

namespace {
    // ここにPhotonのAppIDを貼り付ける
    const char8_t* PHOTON_APP_ID = u8"86120aaf-75dc-41be-abb4-51528e8fccd4";
    const char8_t* PHOTON_APP_VERSION = u8"1.0";

    constexpr uint8_t EV_PLAYER_SYNC = 1;
    constexpr uint8_t EV_BOSS_SYNC = 2;
    constexpr uint8_t EV_BOSS_DAMAGE = 3;
    constexpr uint8_t EV_MAGIC_SPAWN = 4;
    constexpr uint8_t EV_MAGIC_END = 5;
    constexpr uint8_t EV_MAGIC_UPDATE = 6;
}

void NetworkManager::Init() {
    SetAlwaysRunFlag(TRUE); // 非アクティブ時も通信を止めない
    myToken_ = std::random_device{}(); // 起動ごとに固有のIDを生成

    ClientConstructOptions opts{};
    opts.AppId = PHOTON_APP_ID;
    opts.AppVersion = PHOTON_APP_VERSION;
    opts.Protocol = ConnectionProtocol::TCP;

    client_ = std::make_unique<RealtimeClient>(opts);

    // 味方プレイヤーの座標受信
    subPlayerSync_ = client_->SubscribeEvent<PlayerSyncPacket>(
        EV_PLAYER_SYNC, [this](int senderId, const PlayerSyncPacket& pkt) {
            remotePlayers_[senderId] = { pkt.pos, pkt.rot, pkt.animType };
        });

    // ボスの座標・HP受信（ゲスト側で使用）
    subBossSync_ = client_->SubscribeEvent<BossSyncPacket>(
        EV_BOSS_SYNC, [this](int senderId, const BossSyncPacket& pkt) {
            latestBossData_ = pkt;
            hasBossSync_ = true;
        });

    // ゲストからのボスダメージ受信（ホスト側で使用）
    subBossDamage_ = client_->SubscribeEvent<BossDamagePacket>(
        EV_BOSS_DAMAGE, [this](int senderId, const BossDamagePacket& pkt) {
            pendingBossDamage_ += pkt.damage;
        });

    // 味方の魔法発射受信
    subMagicSpawn_ = client_->SubscribeEvent<MagicSpawnPacket>(
        EV_MAGIC_SPAWN, [this](int senderId, const MagicSpawnPacket& pkt) {
            if (pkt.senderToken == myToken_) return; // 自分が撃った魔法の跳ね返りは無視
            pendingMagicSpawns_.push_back(pkt);
        });

    // 味方の魔法終了受信（ゾルトラーク停止）
    subMagicEnd_ = client_->SubscribeEvent<MagicEndPacket>(
        EV_MAGIC_END, [this](int senderId, const MagicEndPacket& pkt) {
            if (pkt.senderToken == myToken_) return;
            pendingMagicEnds_.push_back(pkt.senderToken);
        });

    // 味方の魔法位置・方向更新受信
    subMagicUpdate_ = client_->SubscribeEvent<MagicUpdatePacket>(
        EV_MAGIC_UPDATE, [this](int senderId, const MagicUpdatePacket& pkt) {
            if (pkt.senderToken == myToken_) return;
            pendingMagicUpdates_.push_back(pkt);
        });

    // プレイヤー退出時にリストから削除
    subPlayerLeft_ = client_->OnPlayerLeft.Subscribe([this](int playerNumber, bool) {
        remotePlayers_.erase(playerNumber);
        });

    // サーバーへ接続開始（自動で最適リージョンを選択）
    client_->Connect();

    // エラー発生時にメッセージを記録
    subError_ = client_->OnError.Subscribe([this](ClientError err, RealtimeCore::Common::StringViewType msg) {
        std::string msgStr(reinterpret_cast<const char*>(msg.data()), msg.size());
        lastError_ = "Err:" + std::to_string(static_cast<int>(err)) + " " + msgStr;
        });
}

void NetworkManager::Update() {
    if (!client_) return;

    // 毎フレーム必ず通信処理を進める
    client_->Service();

    // サーバー接続完了後、まだ部屋に入っていなければ自動で部屋を作成or参加
    if (client_->IsConnected() && !client_->IsInRoom() && !joinRequested_) {
        joinRequested_ = true;
        CreateRoomOptions createOpts{};
        createOpts.MaxPlayers = 4; // 最大4人協力
        client_->JoinOrCreateRoom(u8"BossRaidRoom01", createOpts);
    }
}

void NetworkManager::Finalize() {
    if (client_) {
        client_->Disconnect();
        client_.reset();
    }
}

bool NetworkManager::IsInRoom() const {
    return client_ && client_->IsInRoom();
}

bool NetworkManager::IsHost() const {
    if (!IsInRoom()) return true; // オフライン時は自分がホスト扱い
    auto room = client_->GetCurrentRoom();
    if (!room) return true;
    return room->IsMasterClient();
}

void NetworkManager::SendPlayerTransform(const VECTOR& pos, const VECTOR& rot, int animType) {
    if (!IsInRoom()) return;
    PlayerSyncPacket pkt{ pos, rot, animType };
    client_->SendEvent(EV_PLAYER_SYNC, pkt);
}

void NetworkManager::SendBossState(const VECTOR& pos, const VECTOR& rot, int hp) {
    if (!IsInRoom()) return;
    BossSyncPacket pkt{ pos, rot, hp };
    client_->SendEvent(EV_BOSS_SYNC, pkt);
}

void NetworkManager::SendBossDamage(int damage) {
    if (!IsInRoom() || damage <= 0) return;
    BossDamagePacket pkt{ damage };
    client_->SendEvent(EV_BOSS_DAMAGE, pkt);
}

void NetworkManager::SendMagicSpawn(const std::string& spellName, const VECTOR& pos, const VECTOR& dir) {
    if (!IsInRoom()) return;
    MagicSpawnPacket pkt{};
    pkt.senderToken = myToken_;
    strncpy_s(pkt.spellName, spellName.c_str(), sizeof(pkt.spellName) - 1);
    pkt.pos = pos;
    pkt.dir = dir;
    client_->SendEvent(EV_MAGIC_SPAWN, pkt);
}

void NetworkManager::SendMagicEnd() {
    if (!IsInRoom()) return;
    MagicEndPacket pkt{ myToken_ };
    client_->SendEvent(EV_MAGIC_END, pkt);
}

void NetworkManager::SendMagicUpdate(const VECTOR& pos, const VECTOR& dir) {
    if (!IsInRoom()) return;
    MagicUpdatePacket pkt{ myToken_, pos, dir };
    client_->SendEvent(EV_MAGIC_UPDATE, pkt);
}

int NetworkManager::ConsumePendingBossDamage() {
    int dmg = pendingBossDamage_;
    pendingBossDamage_ = 0;
    return dmg;
}

std::vector<MagicSpawnPacket> NetworkManager::ConsumePendingMagicSpawns() {
    std::vector<MagicSpawnPacket> list = std::move(pendingMagicSpawns_);
    pendingMagicSpawns_.clear();
    return list;
}

std::vector<uint32_t> NetworkManager::ConsumePendingMagicEnds() {
    std::vector<uint32_t> list = std::move(pendingMagicEnds_);
    pendingMagicEnds_.clear();
    return list;
}

std::vector<MagicUpdatePacket> NetworkManager::ConsumePendingMagicUpdates() {
    std::vector<MagicUpdatePacket> list = std::move(pendingMagicUpdates_);
    pendingMagicUpdates_.clear();
    return list;
}

int NetworkManager::GetConnectionStateInt() const {
    if (!client_) return -1;
    return static_cast<int>(client_->GetState());
}
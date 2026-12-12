#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <DxLib.h>
#include <RealtimeCore/Matchmaking/RealtimeClient.h>

#ifdef _DEBUG
#pragma comment(lib, "matchmaking_windows_x86_64_debug_mtd.lib")
#pragma comment(lib, "common_windows_x86_64_debug_mtd.lib")
#pragma comment(lib, "LoadBalancing-cpp_windows_x86_64_debug_mtd.lib")
#pragma comment(lib, "Photon-cpp_windows_x86_64_debug_mtd.lib")
#pragma comment(lib, "Common-cpp_windows_x86_64_debug_mtd.lib")
#else
#pragma comment(lib, "matchmaking_windows_x86_64_release_mt.lib")
#pragma comment(lib, "common_windows_x86_64_release_mt.lib")
#pragma comment(lib, "LoadBalancing-cpp_windows_x86_64_release_mt.lib")
#pragma comment(lib, "Photon-cpp_windows_x86_64_release_mt.lib")
#pragma comment(lib, "Common-cpp_windows_x86_64_release_mt.lib")
#endif
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "iphlpapi.lib")

// パケット定義（メモリの隙間を詰めて通信量を最小化）
#pragma pack(push, 1)
// 1. プレイヤーの座標・回転同期用
struct PlayerSyncPacket {
    VECTOR pos;
    VECTOR rot;
    int animType;
};

// 2. ボスの座標・回転・HP同期用（ホスト→ゲスト）
struct BossSyncPacket {
    VECTOR pos;
    VECTOR rot;
    int hp;
};

// 3. ボスへのダメージ通知用（ゲスト→ホスト）
struct BossDamagePacket {
    int damage;
};

// 4. 魔法発射同期用
struct MagicSpawnPacket {
    uint32_t senderToken;
    char spellName[32];
    VECTOR pos;
    VECTOR dir;
};

// 5. 魔法終了同期用（ゾルトラーク停止通知）
struct MagicEndPacket {
    uint32_t senderToken;
};

// 6. 魔法追従同期用（ゾルトラーク照射中の位置・方向更新）
struct MagicUpdatePacket {
    uint32_t senderToken;
    VECTOR pos;
    VECTOR dir;
};
#pragma pack(pop)

// 受信した味方プレイヤーの情報
struct RemotePlayerInfo {
    VECTOR pos = { 0.0f, 100.0f, 0.0f };
    VECTOR rot = { 0.0f, 0.0f, 0.0f };
    int animType = 0;
};

class NetworkManager {
public:
    static NetworkManager& GetInstance() {
        static NetworkManager instance;
        return instance;
    }

    void Init();
    void Update();
    void Finalize();

    // 状態取得
    bool IsInRoom() const;
    bool IsHost() const;

    // データ送信
    void SendPlayerTransform(const VECTOR& pos, const VECTOR& rot, int animType = 0);
    void SendBossState(const VECTOR& pos, const VECTOR& rot, int hp);
    void SendBossDamage(int damage);
    void SendMagicSpawn(const std::string& spellName, const VECTOR& pos, const VECTOR& dir);
    void SendMagicEnd();
    void SendMagicUpdate(const VECTOR& pos, const VECTOR& dir);

    // 受信データ取得
    const std::map<int, RemotePlayerInfo>& GetRemotePlayers() const { return remotePlayers_; }
    bool HasBossSyncData() const { return hasBossSync_; }
    const BossSyncPacket& GetLatestBossData() const { return latestBossData_; }
    int ConsumePendingBossDamage(); // ホスト用：ゲストから届いたダメージを取り出す
    std::vector<MagicSpawnPacket> ConsumePendingMagicSpawns();   // 味方が撃った魔法一覧を取り出す
    std::vector<uint32_t> ConsumePendingMagicEnds();             // 味方が止めた魔法の送信者一覧を取り出す
    std::vector<MagicUpdatePacket> ConsumePendingMagicUpdates(); // 味方が照射中の位置・向き更新一覧を取り出す

    int GetConnectionStateInt() const;
    const std::string& GetLastError() const { return lastError_; }

private:
    NetworkManager() = default;
    ~NetworkManager() = default;

    std::unique_ptr<RealtimeCore::Matchmaking::RealtimeClient> client_;

    // イベント購読ハンドル（破棄されると受信が止まるためメンバで保持）
    RealtimeCore::Common::Subscription subPlayerSync_;
    RealtimeCore::Common::Subscription subBossSync_;
    RealtimeCore::Common::Subscription subBossDamage_;
    RealtimeCore::Common::Subscription subPlayerLeft_;
    RealtimeCore::Common::Subscription subMagicSpawn_;
    RealtimeCore::Common::Subscription subMagicEnd_;
    RealtimeCore::Common::Subscription subMagicUpdate_;
    RealtimeCore::Common::Subscription subError_;

    uint32_t myToken_ = 0;
    bool joinRequested_ = false;
    std::map<int, RemotePlayerInfo> remotePlayers_;

    bool hasBossSync_ = false;
    BossSyncPacket latestBossData_{};
    int pendingBossDamage_ = 0;
    std::vector<MagicSpawnPacket> pendingMagicSpawns_;
    std::vector<uint32_t> pendingMagicEnds_;
    std::vector<MagicUpdatePacket> pendingMagicUpdates_;

    std::string lastError_ = "なし";
};
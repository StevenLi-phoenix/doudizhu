#include "doudizhu/game_state.h"
#include <array>

namespace doudizhu {

// Zobrist 表：[player][rank][count] -> random uint64
// 懒初始化
static uint64_t zobrist_table[NUM_PLAYERS][NUM_RANKS][5] = {};
static uint64_t zobrist_turn[NUM_PLAYERS]     = {};
static uint64_t zobrist_pass[3]               = {};

static void init_zobrist() {
    static bool inited = false;
    if (inited) return;
    inited = true;
    uint64_t s = 0xDEADBEEFCAFE42ULL;
    auto next = [&]() -> uint64_t {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        return s;
    };
    for (int p = 0; p < NUM_PLAYERS; ++p)
        for (int r = 0; r < NUM_RANKS; ++r)
            for (int c = 0; c < 5; ++c)
                zobrist_table[p][r][c] = next();
    for (int p = 0; p < NUM_PLAYERS; ++p)
        zobrist_turn[p] = next();
    for (int i = 0; i < 3; ++i)
        zobrist_pass[i] = next();
}

GameState GameState::apply(const Move& m) const {
    GameState next = *this;
    int player = current_player;

    if (m.is_pass()) {
        next.pass_count++;
    } else {
        // 从当前玩家手牌移除出的牌
        CardSet cs = m.to_card_set();
        next.hands[player] = hands[player] - cs;
        next.last_move        = m;
        next.last_move_player = static_cast<uint8_t>(player);
        next.pass_count       = 0;
    }

    // 下一位玩家
    next.current_player = static_cast<uint8_t>((player + 1) % NUM_PLAYERS);

    // 连续两个 PASS 后，轮回到上一个出牌的玩家
    if (next.pass_count >= 2) {
        next.current_player = next.last_move_player;
        next.pass_count     = 0;
        next.last_move      = Move::pass(); // 重置台面（自由出牌）
    }

    return next;
}

bool GameState::is_terminal() const {
    for (int p = 0; p < NUM_PLAYERS; ++p)
        if (hands[p].empty()) return true;
    return false;
}

int GameState::winner() const {
    // 地主赢：hands[0] 为空
    if (hands[LANDLORD].empty()) return LANDLORD;
    // 农民赢：hands[1] 或 hands[2] 为空
    return 1; // 农民方
}

uint64_t GameState::hash() const {
    init_zobrist();
    uint64_t h = 0;
    for (int p = 0; p < NUM_PLAYERS; ++p)
        for (int r = 0; r < NUM_RANKS; ++r) {
            int c = hands[p].count(static_cast<Rank>(r));
            h ^= zobrist_table[p][r][c];
        }
    h ^= zobrist_turn[current_player];
    h ^= zobrist_pass[pass_count < 3 ? pass_count : 2];
    return h;
}

} // namespace doudizhu

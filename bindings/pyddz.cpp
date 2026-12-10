#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include "doudizhu/engine.h"
#include "doudizhu/evaluator.h"
#include "doudizhu/move_gen.h"
#include <chrono>
#include <sstream>
#include <thread>

namespace py = pybind11;
using namespace doudizhu;

// ---- 字符串 → CardSet ----
static CardSet parse_hand(const std::string& s) {
    return CardSet::from_string(s);
}

// ---- 字符串 → Move（台面出牌）----
// 解析 Move::to_string() 格式："TYPE(rank[xlength][+k1[,k2,...]])"
// 例：SOLO(12), TRIO+S(4+0), CHAIN_S(5x5), AIR+S(0x2+3,4)
static Move parse_last_move(const std::string& s) {
    if (s.empty() || s == "PASS") return Move::pass();

    // 数字编码向后兼容
    bool all_digits = true;
    for (char c : s) if (!std::isdigit(static_cast<unsigned char>(c))) { all_digits = false; break; }
    if (all_digits) {
        try { return Move::decode(static_cast<uint32_t>(std::stoul(s))); } catch (...) {}
    }

    auto paren_open  = s.find('(');
    auto paren_close = s.rfind(')');
    if (paren_open == std::string::npos || paren_close == std::string::npos)
        return Move::pass();

    const std::string type_str = s.substr(0, paren_open);
    const std::string body     = s.substr(paren_open + 1, paren_close - paren_open - 1);

    static const char* kTypeNames[] = {
        "PASS","SOLO","PAIR","TRIO","TRIO+S","TRIO+P",
        "CHAIN_S","CHAIN_P","CHAIN_T","AIR+S","AIR+P",
        "4+2S","4+2P","BOMB","ROCKET"
    };
    MoveType type = NUM_MOVE_TYPES;
    for (int i = 0; i < static_cast<int>(NUM_MOVE_TYPES); ++i) {
        if (type_str == kTypeNames[i]) { type = static_cast<MoveType>(i); break; }
    }
    if (type == NUM_MOVE_TYPES || type == MOVE_PASS) return Move::pass();

    Move m;
    m.type = type;
    m.num_kickers = 0;

    // body = "rank[xlength][+k1[,k2,...]]"
    auto plus_pos = body.find('+');
    const std::string main_part   = (plus_pos != std::string::npos) ? body.substr(0, plus_pos) : body;
    const std::string kicker_part = (plus_pos != std::string::npos) ? body.substr(plus_pos + 1) : "";

    auto x_pos = main_part.find('x');
    if (x_pos != std::string::npos) {
        m.rank   = static_cast<uint8_t>(std::stoi(main_part.substr(0, x_pos)));
        m.length = static_cast<uint8_t>(std::stoi(main_part.substr(x_pos + 1)));
    } else {
        m.rank   = static_cast<uint8_t>(std::stoi(main_part));
        m.length = 1;
    }

    if (!kicker_part.empty()) {
        std::stringstream kss(kicker_part);
        std::string token;
        while (std::getline(kss, token, ',') && m.num_kickers < 5) {
            if (!token.empty())
                m.kickers[m.num_kickers++] = static_cast<uint8_t>(std::stoi(token));
        }
    }
    return m;
}

// 创建指定张数的占位手牌（内容不重要，只需 total() 正确）
static CardSet make_placeholder_hand(int count) {
    CardSet cs;
    int remaining = count;
    for (int r = 0; r < NUM_RANKS && remaining > 0; ++r) {
        int max_add = (r < static_cast<int>(RANK_SMALL_JOKER)) ? 4 : 1;
        int add     = std::min(max_add, remaining);
        cs.add(static_cast<Rank>(r), add);
        remaining -= add;
    }
    return cs;
}

// ---- 构建 GameState ----
// remaining_counts: 按玩家位置索引 [p0_count, p1_count, p2_count]
static GameState build_state(
    const std::string& my_hand_str,
    int my_player,
    const std::vector<std::string>& opp_hands,
    const std::string& played_str,
    const std::vector<int>& remaining_counts,
    const std::string& last_move_str,
    int last_move_player)
{
    GameState s;
    s.hands[my_player] = parse_hand(my_hand_str);

    int opp_idx = 0;
    for (int p = 0; p < NUM_PLAYERS; ++p) {
        if (p == my_player) continue;
        if (opp_idx < static_cast<int>(opp_hands.size())) {
            s.hands[p] = parse_hand(opp_hands[opp_idx++]);
        } else {
            // 暗牌：用 remaining_counts[p]（按玩家位置索引）设定正确张数
            int n = (p < static_cast<int>(remaining_counts.size()))
                    ? remaining_counts[p] : 17;
            s.hands[p] = make_placeholder_hand(n);
        }
    }

    s.current_player   = static_cast<uint8_t>(my_player);
    s.last_move        = parse_last_move(last_move_str);
    s.last_move_player = static_cast<uint8_t>(last_move_player);
    s.pass_count       = s.last_move.is_pass() ? 2 : 0;
    return s;
}

// ---- Python 结果对象 ----
struct PyMoveScore {
    std::string move;
    double win_rate;
    int visits;
};

struct PyAnalyzeResult {
    std::string best_move;
    double win_rate;
    double time_sec;
    std::vector<PyMoveScore> all_moves;
};

struct PyDealResult {
    std::string hand0, hand1, hand2, kitty; // hand0/1/2 各 17 张，kitty 3 张底牌
};

// ---- 主要 API 函数 ----

static PyAnalyzeResult py_analyze(
    const std::string& my_hand,
    int my_player,
    const std::string& played_cards,
    const std::vector<int>& remaining_counts,
    const std::string& last_move,
    int last_move_player,
    const std::string& mode,
    int mcts_iterations,
    const std::vector<std::string>& opponent_hands)
{
    constexpr int BUDGET_MS = 950;  // 1s 预算留 50ms 余量给 Python 层

    EngineConfig cfg;
    // 每次 move 的时间预算：AB 和 MCTS 都受同一 950ms 限制
    cfg.ab.time_limit        = std::chrono::milliseconds(BUDGET_MS);
    cfg.mcts.time_limit      = std::chrono::milliseconds(BUDGET_MS);
    // 纯时间驱动：时间限制是唯一约束，iterations 设为 INT_MAX 避免提前截止
    // （mcts_iterations API 参数仍保留，但在有 time_limit 时不再生效）
    cfg.mcts.iterations      = std::numeric_limits<int>::max();

    // 并行线程数：每线程分到的时间相同，iterations 按比例缩小以避免重复计时
    int hw = static_cast<int>(std::thread::hardware_concurrency());
    cfg.mcts.num_threads     = (hw > 1) ? hw : 1;

    if (mode == "perfect") cfg.mode = EngineMode::PERFECT;
    else if (mode == "imperfect") cfg.mode = EngineMode::IMPERFECT;
    else cfg.mode = EngineMode::AUTO;

    Engine eng(cfg);

    GameState state = build_state(my_hand, my_player, opponent_hands,
                                   played_cards, remaining_counts,
                                   last_move, last_move_player);

    CardSet played = parse_hand(played_cards);
    EngineResult result;

    bool perfect = !opponent_hands.empty() && mode != "imperfect";
    if (perfect)
        result = eng.search_perfect(state);
    else
        result = eng.search_imperfect(state, my_player, played);

    PyAnalyzeResult r;
    r.best_move = result.best_move.to_string();
    r.win_rate  = result.win_rate;
    r.time_sec  = result.time_sec;
    for (auto& ms : result.all_moves)
        r.all_moves.push_back({ms.move.to_string(),
                                ms.win_rate, ms.visits});
    return r;
}

static double py_win_rate(
    const std::string& my_hand,
    int my_player,
    const std::string& played_cards,
    const std::vector<int>& remaining_counts,
    int samples)
{
    constexpr int BUDGET_MS = 950;
    EngineConfig cfg;
    cfg.mcts.time_limit  = std::chrono::milliseconds(BUDGET_MS);
    cfg.mcts.iterations  = (samples > 0) ? samples : 1'000'000;
    int hw = static_cast<int>(std::thread::hardware_concurrency());
    cfg.mcts.num_threads = (hw > 1) ? hw : 1;
    Engine eng(cfg);

    GameState state;
    state.hands[my_player]  = parse_hand(my_hand);
    state.current_player    = static_cast<uint8_t>(my_player);
    state.pass_count        = 2;
    state.last_move         = Move::pass();

    // 为其他玩家设置占位手牌，使 cards_remaining() 返回正确值
    // MCTS DealSampler 只依赖 total()，不依赖实际牌面
    for (int p = 0; p < NUM_PLAYERS; ++p) {
        if (p == my_player) continue;
        int n = (p < static_cast<int>(remaining_counts.size())) ? remaining_counts[p] : 17;
        state.hands[p] = make_placeholder_hand(n);
    }

    CardSet played = parse_hand(played_cards);
    return eng.win_rate(state, my_player, played, samples);
}

static std::vector<std::string> py_legal_moves(
    const std::string& hand_str,
    const std::string& last_move_str)
{
    CardSet hand = parse_hand(hand_str);
    Move to_beat = parse_last_move(last_move_str);

    std::vector<Move> moves;
    if (to_beat.is_pass())
        MoveGenerator::generate_all(hand, moves);
    else
        MoveGenerator::generate_responses(hand, to_beat, moves);

    std::vector<std::string> result;
    result.reserve(moves.size());
    for (auto& m : moves)
        result.push_back(m.to_string());
    return result;
}

// ---- apply_move: 将一手牌从手牌中移除，返回新手牌字符串 ----
// move_str 格式与 analyze() 返回的 best_move 相同（如 "SOLO(3)" / "PAIR(5)"）
// 内部通过 legal_moves 枚举 + 字符串匹配找到对应 Move，再用 to_card_set() 移除
static std::string py_apply_move(const std::string& hand_str,
                                  const std::string& last_move_str,
                                  const std::string& move_str) {
    CardSet hand = parse_hand(hand_str);
    if (move_str == "PASS" || move_str.empty()) return hand.to_string();

    Move to_beat = parse_last_move(last_move_str);
    std::vector<Move> moves;
    if (to_beat.is_pass())
        MoveGenerator::generate_all(hand, moves);
    else
        MoveGenerator::generate_responses(hand, to_beat, moves);

    for (const auto& m : moves) {
        if (m.is_pass()) continue;
        if (m.to_string() == move_str) {
            CardSet used = m.to_card_set();
            CardSet result = hand;
            for (int r = 0; r < NUM_RANKS; ++r) {
                int n = used.count(static_cast<Rank>(r));
                if (n > 0) result.remove(static_cast<Rank>(r), n);
            }
            return result.to_string();
        }
    }
    return hand.to_string(); // 未找到则返回原手牌
}

static PyDealResult py_random_deal() {
    CardSet deck = CardSet::full_deck();
    // Seed with nanoseconds since epoch for true randomness each call
    uint64_t rng = static_cast<uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    rng ^= 0xDEADBEEF12345678ULL;

    // Fisher-Yates 展开 54 张
    std::vector<Rank> pool;
    pool.reserve(54);
    for (int r = 0; r < NUM_RANKS; ++r)
        for (int i = 0; i < deck.count(static_cast<Rank>(r)); ++i)
            pool.push_back(static_cast<Rank>(r));

    // 随机打乱
    auto xr = [&]() -> uint64_t {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        return rng;
    };
    for (int i = 53; i > 0; --i) {
        int j = static_cast<int>(xr() % static_cast<uint64_t>(i + 1));
        std::swap(pool[i], pool[j]);
    }

    auto make_hand = [](const std::vector<Rank>& v) {
        CardSet cs;
        for (Rank r : v) cs.add(r);
        return cs.to_string();
    };

    // 17+17+17+3：前 51 张各发 17，后 3 张为底牌
    std::vector<Rank> h0(pool.begin(),      pool.begin() + 17);
    std::vector<Rank> h1(pool.begin() + 17, pool.begin() + 34);
    std::vector<Rank> h2(pool.begin() + 34, pool.begin() + 51);
    std::vector<Rank> kt(pool.begin() + 51, pool.end());

    return {make_hand(h0), make_hand(h1), make_hand(h2), make_hand(kt)};
}

// 静态评估手牌强度（用于抢地主阶段，无需搜索）
// 返回值越高表示手牌越强（炸弹+500、火箭+800、链牌+30、孤张低牌-50）
static int py_evaluate_hand(const std::string& hand_str) {
    CardSet hand = parse_hand(hand_str);
    return Evaluator::evaluate_hand(hand);
}

// ---- pybind11 绑定 ----

PYBIND11_MODULE(pyddz, m) {
    m.doc() = "斗地主 AI 引擎 Python 绑定";

    py::class_<PyMoveScore>(m, "MoveScore")
        .def_readonly("move",     &PyMoveScore::move)
        .def_readonly("win_rate", &PyMoveScore::win_rate)
        .def_readonly("visits",   &PyMoveScore::visits);

    py::class_<PyAnalyzeResult>(m, "AnalyzeResult")
        .def_readonly("best_move", &PyAnalyzeResult::best_move)
        .def_readonly("win_rate",  &PyAnalyzeResult::win_rate)
        .def_readonly("time_sec",  &PyAnalyzeResult::time_sec)
        .def_readonly("all_moves", &PyAnalyzeResult::all_moves);

    py::class_<PyDealResult>(m, "DealResult")
        .def_readonly("hand0",  &PyDealResult::hand0)
        .def_readonly("hand1",  &PyDealResult::hand1)
        .def_readonly("hand2",  &PyDealResult::hand2)
        .def_readonly("kitty",  &PyDealResult::kitty);

    m.def("analyze", &py_analyze,
          py::arg("my_hand"), py::arg("my_player"),
          py::arg("played_cards"), py::arg("remaining_counts"),
          py::arg("last_move") = "",
          py::arg("last_move_player") = 0,
          py::arg("mode") = "auto",
          py::arg("mcts_iterations") = 2000,
          py::arg("opponent_hands") = std::vector<std::string>{},
          "分析局面，返回最优出牌和胜率");

    m.def("win_rate", &py_win_rate,
          py::arg("my_hand"), py::arg("my_player"),
          py::arg("played_cards"), py::arg("remaining_counts"),
          py::arg("samples") = 2000,
          "计算当前阵营胜率");

    m.def("legal_moves", &py_legal_moves,
          py::arg("hand"), py::arg("last_move") = "",
          "枚举手牌中所有合法出牌");

    m.def("random_deal", &py_random_deal,
          "随机发牌，返回三位玩家手牌");

    m.def("apply_move", &py_apply_move,
          py::arg("hand"), py::arg("last_move"), py::arg("move"),
          "从手牌中移除 move 所用的牌，返回新手牌字符串");

    m.def("evaluate_hand", &py_evaluate_hand,
          py::arg("hand"),
          "静态评估手牌强度（用于抢地主选手阶段）");
}

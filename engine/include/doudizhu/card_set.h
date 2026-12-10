#pragma once
#include "card.h"
#include <cstdint>
#include <string>
#include <vector>

namespace doudizhu {

// CardSet：用 uint64_t 的 45 bits 存储手牌
// 每个点数占 3 bits（存 0~4 张），共 15×3=45 bits
//   bits[2:0]   = count(RANK_3)
//   bits[5:3]   = count(RANK_4)
//   ...
//   bits[44:42] = count(RANK_BIG_JOKER)
class CardSet {
public:
    CardSet() : data_(0), total_(0) {}
    explicit CardSet(uint64_t raw);

    // 点数操作
    int  count(Rank r) const;
    void add(Rank r, int n = 1);
    void remove(Rank r, int n = 1);

    // 总张数
    int  total() const { return total_; }
    bool empty() const { return total_ == 0; }

    // 阈值掩码：bit R 置 1 表示该点数 count >= N
    uint16_t has_at_least(int n) const;
    uint16_t has1() const { return has_at_least(1); }
    uint16_t has2() const { return has_at_least(2); }
    uint16_t has3() const { return has_at_least(3); }
    uint16_t has4() const { return has_at_least(4); }

    // 集合操作
    CardSet operator+(const CardSet& o) const;
    CardSet operator-(const CardSet& o) const;
    bool    contains(const CardSet& o) const;
    bool    operator==(const CardSet& o) const { return data_ == o.data_; }
    bool    operator!=(const CardSet& o) const { return data_ != o.data_; }

    uint64_t raw()  const { return data_; }
    uint64_t hash() const { return data_; }

    // 字符串格式："3334AAKK" 等（点数字母，不区分花色）
    // 牌面字符：3-9=数字, 10=T, J=J, Q=Q, K=K, A=A, 2=2, SJ=X, BJ=Y
    std::string to_string() const;
    static CardSet from_string(std::string_view s);

    // 构造满副牌（54张）
    static CardSet full_deck();

    // 随机移出 n 张牌（用于发牌）
    CardSet deal_out(int n, uint64_t& rng_state) const;

private:
    uint64_t data_;  // 45 bits 位板
    int      total_; // 总张数缓存

    static constexpr int BITS = 3;
    static constexpr uint64_t FIELD = 0x7ULL;

    static char rank_to_char(Rank r);
    static Rank char_to_rank(char c);
};

} // namespace doudizhu

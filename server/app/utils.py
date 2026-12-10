"""牌面字符串与引擎对象的转换工具"""
import sys
import os
import logging

logger = logging.getLogger(__name__)

# 点数字符映射（与 C++ 端一致）
# 3-9=数字, T=10, J=J, Q=Q, K=K, A=A, 2=2, X=小王, Y=大王
RANK_CHARS = "3456789TJQKA2XY"
RANK_NAMES = {
    "3": "3", "4": "4", "5": "5", "6": "6", "7": "7",
    "8": "8", "9": "9", "T": "10", "J": "J", "Q": "Q",
    "K": "K", "A": "A", "2": "2", "X": "小王", "Y": "大王",
}

MOVE_TYPE_NAMES = {
    0:  "PASS",
    1:  "单张",
    2:  "对子",
    3:  "三张",
    4:  "三带一",
    5:  "三带对",
    6:  "顺子",
    7:  "连对",
    8:  "飞机",
    9:  "飞机带单",
    10: "飞机带对",
    11: "四带两单",
    12: "四带两对",
    13: "炸弹",
    14: "火箭",
}


def validate_hand_string(s: str) -> str:
    """验证手牌字符串合法性，返回清理后的字符串"""
    s = s.upper()
    valid = set(RANK_CHARS)
    for c in s:
        if c not in valid:
            raise ValueError(f"非法牌面字符: {c!r}，合法字符: {RANK_CHARS}")
    return s


def hand_string_to_display(s: str) -> str:
    """将内部手牌字符串转换为可读格式"""
    return " ".join(RANK_NAMES.get(c, c) for c in s)


def move_str_to_display(move_str: str) -> str:
    """将 Move.to_string() 的输出转换为中文可读格式"""
    if move_str == "PASS":
        return "不出"
    return move_str  # 直接返回引擎格式，前端可进一步渲染

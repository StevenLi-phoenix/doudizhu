"""C++ 引擎的 Python 包装层（通过 pybind11 模块 pyddz 调用）"""
import sys
import os
import logging
from typing import Optional
import random

logger = logging.getLogger(__name__)

# 尝试加载 pybind11 编译的 pyddz 模块
# 构建路径：build/bindings/pyddz.cpython-*.so
_engine = None
_use_mock = False

def _load_engine():
    global _engine, _use_mock
    build_dir = os.path.join(
        os.path.dirname(__file__), "..", "..", "build", "bindings"
    )
    sys.path.insert(0, os.path.abspath(build_dir))
    try:
        import pyddz
        _engine = pyddz
        logger.info("pyddz C++ 引擎加载成功")
    except ImportError as e:
        logger.warning(f"pyddz 未构建，使用 mock 模式: {e}")
        _use_mock = True
    except Exception as e:
        logger.exception(f"pyddz 加载失败（非 ImportError），使用 mock 模式: {e}")
        _use_mock = True


def get_engine():
    if _engine is None and not _use_mock:
        _load_engine()
    return _engine


# ---- Mock 实现（用于测试和开发阶段）----

def _mock_analyze(my_hand: str, my_player: int, played: str,
                   remaining: list[int], last_move: Optional[str],
                   mode: str, iterations: int) -> dict:
    """当 C++ 引擎未编译时，返回随机结果（仅供开发调试）"""
    moves = []
    for c in set(my_hand):
        moves.append({"move": f"SOLO({c})", "win_rate": random.random(),
                       "visits": random.randint(10, 100)})
    moves.sort(key=lambda x: x["win_rate"], reverse=True)
    best = moves[0] if moves else {"move": "PASS", "win_rate": 0.5, "visits": 0}
    return {
        "best_move": best["move"],
        "win_rate": best["win_rate"],
        "time_sec": 0.01,
        "all_moves": moves[:10],
    }


# ---- 公共接口 ----

def analyze(
    my_hand: str,
    my_player: int,
    played_cards: str,
    remaining_counts: list[int],
    last_move: Optional[str],
    last_move_player: int,
    mode: str,
    mcts_iterations: int,
    opponent_hands: Optional[list[str]] = None,
) -> dict:
    eng = get_engine()
    if eng is None or _use_mock:
        return _mock_analyze(my_hand, my_player, played_cards,
                              remaining_counts, last_move, mode, mcts_iterations)
    try:
        result = eng.analyze(
            my_hand=my_hand,
            my_player=my_player,
            played_cards=played_cards,
            remaining_counts=remaining_counts,
            last_move=last_move or "",
            last_move_player=last_move_player,
            mode=mode,
            mcts_iterations=mcts_iterations,
            opponent_hands=opponent_hands or [],
        )
        best_move = result.best_move
        # Guard: if last_move is set, best_move must be same type, BOMB, ROCKET, or PASS
        if last_move and last_move not in ("", "PASS") and best_move not in ("PASS", ""):
            def _mtype(s: str) -> str:
                i = s.find("(")
                return s[:i] if i >= 0 else s
            bt, lt = _mtype(best_move), _mtype(last_move)
            if bt not in ("BOMB", "ROCKET") and bt != lt:
                logger.warning(
                    f"Engine returned type-mismatch best_move={best_move!r} "
                    f"for last_move={last_move!r} — forcing PASS"
                )
                best_move = "PASS"
        return {
            "best_move": best_move,
            "win_rate": result.win_rate,
            "time_sec": result.time_sec,
            "all_moves": [
                {"move": ms.move, "win_rate": ms.win_rate, "visits": ms.visits}
                for ms in result.all_moves
            ],
        }
    except Exception as e:
        logger.exception(
            f"pyddz.analyze raised {type(e).__name__}: {e}  "
            f"hand={my_hand!r} player={my_player} mode={mode!r}"
        )
        raise


def win_rate(
    my_hand: str,
    my_player: int,
    played_cards: str,
    remaining_counts: list[int],
    samples: int,
) -> float:
    eng = get_engine()
    if eng is None or _use_mock:
        return random.uniform(0.3, 0.7)
    try:
        return eng.win_rate(
            my_hand=my_hand,
            my_player=my_player,
            played_cards=played_cards,
            remaining_counts=remaining_counts,
            samples=samples,
        )
    except Exception as e:
        logger.exception(
            f"pyddz.win_rate raised {type(e).__name__}: {e}  "
            f"hand={my_hand!r} player={my_player}"
        )
        raise


def legal_moves(hand: str, last_move: Optional[str]) -> list[str]:
    eng = get_engine()
    if eng is None or _use_mock:
        return [f"SOLO({c})" for c in set(hand)][:10]
    try:
        return eng.legal_moves(hand=hand, last_move=last_move or "")
    except Exception as e:
        logger.exception(
            f"pyddz.legal_moves raised {type(e).__name__}: {e}  "
            f"hand={hand!r} last_move={last_move!r}"
        )
        raise


def random_deal() -> tuple[list[str], str]:
    """随机发牌，返回 ([手牌0(17张), 手牌1(17张), 手牌2(17张)], 底牌3张)"""
    eng = get_engine()
    if eng is None or _use_mock:
        return _mock_deal()
    try:
        result = eng.random_deal()
        return [result.hand0, result.hand1, result.hand2], result.kitty
    except Exception as e:
        logger.exception(f"pyddz.random_deal raised {type(e).__name__}: {e}")
        raise


def evaluate_hand(hand: str) -> int:
    """静态评估手牌强度（越高越适合当地主）"""
    eng = get_engine()
    if eng is None or _use_mock:
        return 0
    try:
        return eng.evaluate_hand(hand=hand)
    except Exception as e:
        logger.exception(f"pyddz.evaluate_hand raised {type(e).__name__}: {e}  hand={hand!r}")
        raise


def apply_move(hand: str, last_move: Optional[str], move: str) -> str:
    """从手牌中移除 move 所用的牌，返回新手牌字符串。"""
    eng = get_engine()
    if eng is None or _use_mock:
        return hand
    try:
        return eng.apply_move(hand=hand, last_move=last_move or "", move=move)
    except Exception as e:
        logger.exception(
            f"pyddz.apply_move raised {type(e).__name__}: {e}  "
            f"hand={hand!r} move={move!r}"
        )
        raise


def _mock_deal() -> tuple[list[str], str]:
    all_cards = list("3" * 4 + "4" * 4 + "5" * 4 + "6" * 4 + "7" * 4 +
                     "8" * 4 + "9" * 4 + "T" * 4 + "J" * 4 + "Q" * 4 +
                     "K" * 4 + "A" * 4 + "2" * 4 + "X" + "Y")
    random.shuffle(all_cards)
    hands = [
        "".join(sorted(all_cards[:17])),
        "".join(sorted(all_cards[17:34])),
        "".join(sorted(all_cards[34:51])),
    ]
    kitty = "".join(sorted(all_cards[51:]))
    return hands, kitty

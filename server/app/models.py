from pydantic import BaseModel, Field
from typing import Optional, Literal
import random


class AnalyzeRequest(BaseModel):
    """完全信息 / 不完全信息分析请求"""
    my_hand: str = Field(..., description="当前玩家手牌，如 '3456TJQKA2XY'")
    my_player: int = Field(0, ge=0, le=2, description="当前玩家编号：0=地主,1/2=农民")
    # 完全信息模式需要提供全部手牌
    opponent_hands: Optional[list[str]] = Field(
        None, description="对手手牌（完全信息模式）"
    )
    played_cards: str = Field("", description="已出过的所有牌")
    remaining_counts: Optional[list[int]] = Field(
        None, description="各玩家剩余牌数（暗牌模式）"
    )
    last_move: Optional[str] = Field(None, description="台面上的出牌，空表示自由出牌")
    last_move_player: int = Field(0, ge=0, le=2)
    mode: Literal["perfect", "imperfect", "auto"] = "auto"
    mcts_iterations: int = Field(2000, ge=100, le=50000)


class MoveScore(BaseModel):
    move: str
    win_rate: float
    visits: int


class AnalyzeResponse(BaseModel):
    best_move: str
    win_rate: float
    time_sec: float
    all_moves: list[MoveScore]


class WinRateRequest(BaseModel):
    my_hand: str
    my_player: int = Field(0, ge=0, le=2)
    played_cards: str = ""
    remaining_counts: Optional[list[int]] = None
    samples: int = Field(2000, ge=100, le=20000)


class WinRateResponse(BaseModel):
    win_rate: float


class LegalMovesRequest(BaseModel):
    hand: str
    last_move: Optional[str] = None  # None = 自由出牌


class LegalMovesResponse(BaseModel):
    moves: list[str]
    count: int


class DealResponse(BaseModel):
    hands: list[str]  # [玩家0手牌(17张), 玩家1手牌(17张), 玩家2手牌(17张)]
    kitty: str        # 3张底牌（抢地主后归地主）
    landlord: int = 0


class ApplyMoveRequest(BaseModel):
    hand: str
    last_move: Optional[str] = None
    move: str


class ApplyMoveResponse(BaseModel):
    hand: str


class EvaluateHandRequest(BaseModel):
    hand: str


class EvaluateHandResponse(BaseModel):
    score: int

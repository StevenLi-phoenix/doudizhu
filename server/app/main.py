import logging
import os
import time
from fastapi import FastAPI, HTTPException, Request
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse, JSONResponse

from .models import (
    AnalyzeRequest, AnalyzeResponse, MoveScore,
    WinRateRequest, WinRateResponse,
    LegalMovesRequest, LegalMovesResponse,
    DealResponse,
    ApplyMoveRequest, ApplyMoveResponse,
    EvaluateHandRequest, EvaluateHandResponse,
)
from .utils import validate_hand_string
from . import engine_wrapper as engine

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(name)s: %(message)s",
    datefmt="%Y-%m-%d %H:%M:%S",
)
logger = logging.getLogger(__name__)

app = FastAPI(
    title="斗地主 AI 引擎 API",
    description="C++ Alpha-Beta + MCTS 搜索引擎，FastAPI 封装",
    version="0.1.0",
)

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"],
)


@app.middleware("http")
async def log_requests(request: Request, call_next):
    t0 = time.perf_counter()
    try:
        response = await call_next(request)
    except Exception:
        logger.exception(f"Middleware caught unhandled exception on {request.method} {request.url.path}")
        raise
    dt = time.perf_counter() - t0
    logger.info(f"{request.method} {request.url.path} → {response.status_code} ({dt:.3f}s)")
    return response


@app.exception_handler(Exception)
async def global_exception_handler(request: Request, exc: Exception):
    logger.exception(
        f"Unhandled exception: {type(exc).__name__}: {exc}  "
        f"[{request.method} {request.url.path}]"
    )
    return JSONResponse(
        status_code=500,
        content={"detail": "Internal server error", "type": type(exc).__name__},
    )


@app.get("/health")
async def health():
    return {"status": "ok", "engine": "mock" if engine._use_mock else "pyddz"}


@app.post("/api/analyze", response_model=AnalyzeResponse)
async def analyze(req: AnalyzeRequest):
    """
    分析当前局面，返回最优出牌和胜率。

    - **perfect 模式**：所有手牌已知（Alpha-Beta 精确求解）
    - **imperfect 模式**：只知道自己的牌（MCTS + 采样）
    - **auto**：总张数 <= 15 时用 perfect，否则用 imperfect
    """
    try:
        my_hand     = validate_hand_string(req.my_hand)
        played      = validate_hand_string(req.played_cards)
        opp_hands   = None
        if req.opponent_hands:
            opp_hands = [validate_hand_string(h) for h in req.opponent_hands]

        remaining = req.remaining_counts or [
            20 - len(my_hand) if req.my_player == 0 else 17 - len(my_hand),
            17, 17,
        ]

        result = engine.analyze(
            my_hand=my_hand,
            my_player=req.my_player,
            played_cards=played,
            remaining_counts=remaining,
            last_move=req.last_move,
            last_move_player=req.last_move_player,
            mode=req.mode,
            mcts_iterations=req.mcts_iterations,
            opponent_hands=opp_hands,
        )
        return AnalyzeResponse(
            best_move=result["best_move"],
            win_rate=result["win_rate"],
            time_sec=result["time_sec"],
            all_moves=[MoveScore(**ms) for ms in result["all_moves"]],
        )
    except ValueError as e:
        logger.warning(f"analyze bad request: {e}  hand={req.my_hand!r}")
        raise HTTPException(status_code=400, detail=str(e))
    except Exception as e:
        logger.exception(f"analyze failed: {type(e).__name__}: {e}  hand={req.my_hand!r}")
        raise HTTPException(status_code=500, detail=str(e))


@app.post("/api/win-rate", response_model=WinRateResponse)
async def win_rate_api(req: WinRateRequest):
    """计算当前玩家所在阵营的胜率（暗牌 MCTS 采样）"""
    try:
        my_hand = validate_hand_string(req.my_hand)
        played  = validate_hand_string(req.played_cards)
        remaining = req.remaining_counts or [20, 17, 17]

        wr = engine.win_rate(
            my_hand=my_hand,
            my_player=req.my_player,
            played_cards=played,
            remaining_counts=remaining,
            samples=req.samples,
        )
        return WinRateResponse(win_rate=round(wr, 4))
    except ValueError as e:
        logger.warning(f"win-rate bad request: {e}  hand={req.my_hand!r}")
        raise HTTPException(status_code=400, detail=str(e))
    except Exception as e:
        logger.exception(f"win-rate failed: {type(e).__name__}: {e}  hand={req.my_hand!r}")
        raise HTTPException(status_code=500, detail=str(e))


@app.post("/api/legal-moves", response_model=LegalMovesResponse)
async def legal_moves_api(req: LegalMovesRequest):
    """枚举手牌中所有合法出牌"""
    try:
        hand = validate_hand_string(req.hand)
        moves = engine.legal_moves(hand=hand, last_move=req.last_move)
        return LegalMovesResponse(moves=moves, count=len(moves))
    except ValueError as e:
        logger.warning(f"legal-moves bad request: {e}  hand={req.hand!r}")
        raise HTTPException(status_code=400, detail=str(e))
    except Exception as e:
        logger.exception(f"legal-moves failed: {type(e).__name__}: {e}  hand={req.hand!r}")
        raise HTTPException(status_code=500, detail=str(e))


_WEB_DIR = os.path.normpath(
    os.path.join(os.path.dirname(__file__), "..", "..", "web")
)


@app.get("/", include_in_schema=False)
async def serve_ui():
    """Serve the web UI."""
    return FileResponse(os.path.join(_WEB_DIR, "index.html"))


@app.post("/api/apply-move", response_model=ApplyMoveResponse)
async def apply_move_api(req: ApplyMoveRequest):
    """从手牌中移除 move 所用的牌，返回新手牌字符串"""
    try:
        hand = validate_hand_string(req.hand)
        new_hand = engine.apply_move(
            hand=hand,
            last_move=req.last_move,
            move=req.move,
        )
        return ApplyMoveResponse(hand=new_hand)
    except ValueError as e:
        logger.warning(f"apply-move bad request: {e}  hand={req.hand!r}")
        raise HTTPException(status_code=400, detail=str(e))
    except Exception as e:
        logger.exception(f"apply-move failed: {type(e).__name__}: {e}")
        raise HTTPException(status_code=500, detail=str(e))


@app.post("/api/deal", response_model=DealResponse)
async def deal_api():
    """随机发牌（54张，各17张 + 底牌3张，抢地主后由前端分配）"""
    try:
        hands, kitty = engine.random_deal()
        return DealResponse(hands=hands, kitty=kitty, landlord=0)
    except Exception as e:
        logger.exception(f"deal failed: {type(e).__name__}: {e}")
        raise HTTPException(status_code=500, detail=str(e))


@app.post("/api/evaluate-hand", response_model=EvaluateHandResponse)
async def evaluate_hand_api(req: EvaluateHandRequest):
    """静态评估手牌强度（用于抢地主阶段快速估分）"""
    try:
        hand = validate_hand_string(req.hand)
        score = engine.evaluate_hand(hand)
        return EvaluateHandResponse(score=score)
    except ValueError as e:
        raise HTTPException(status_code=400, detail=str(e))
    except Exception as e:
        logger.exception(f"evaluate-hand failed: {type(e).__name__}: {e}")
        raise HTTPException(status_code=500, detail=str(e))

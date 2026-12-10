"""FastAPI 端点集成测试（使用 httpx TestClient，引擎为 mock 模式）"""
import pytest
from fastapi.testclient import TestClient

# 强制进入 mock 模式（不依赖 C++ 构建）
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

from app import engine_wrapper
engine_wrapper._use_mock = True  # 跳过 C++ 引擎加载

from app.main import app

client = TestClient(app)


def test_health():
    r = client.get("/health")
    assert r.status_code == 200
    assert r.json()["status"] == "ok"


def test_deal():
    r = client.post("/api/deal")
    assert r.status_code == 200
    data = r.json()
    assert len(data["hands"]) == 3
    # 地主20张，农民各17张
    total = sum(len(h) for h in data["hands"])
    assert total == 54


def test_legal_moves_free_play():
    r = client.post("/api/legal-moves", json={"hand": "3456A"})
    assert r.status_code == 200
    data = r.json()
    assert data["count"] > 0
    assert len(data["moves"]) == data["count"]


def test_legal_moves_invalid_char():
    r = client.post("/api/legal-moves", json={"hand": "3456Z"})  # Z 非法
    assert r.status_code == 400


def test_win_rate_basic():
    r = client.post("/api/win-rate", json={
        "my_hand": "3456A",
        "my_player": 0,
        "played_cards": "",
        "samples": 100,
    })
    assert r.status_code == 200
    data = r.json()
    assert 0.0 <= data["win_rate"] <= 1.0


def test_analyze_basic():
    r = client.post("/api/analyze", json={
        "my_hand": "3456A",
        "my_player": 0,
        "played_cards": "",
        "mode": "imperfect",
        "mcts_iterations": 200,
    })
    assert r.status_code == 200
    data = r.json()
    assert "best_move" in data
    assert "win_rate" in data
    assert 0.0 <= data["win_rate"] <= 1.0


def test_analyze_invalid_hand():
    r = client.post("/api/analyze", json={
        "my_hand": "3456Z",  # Z 非法
        "my_player": 0,
    })
    assert r.status_code == 400

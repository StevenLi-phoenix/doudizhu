![](./hero.svg)

# DouDiZhu (斗地主)

A Dou Dizhu (Chinese "Fight the Landlord") card game played in the browser against an AI. The search engine is written in C++ (alpha-beta for open hands, Monte Carlo tree search with sampling when the other hands are hidden), exposed to Python through pybind11, and served by a FastAPI app that also serves the web page. The page can give move suggestions and win rates, and any seat can be handed to the AI.

## How it works

- `engine/` is the C++17 engine: card sets, move generation, game state, evaluator, alpha-beta, MCTS and a hidden-hand sampler. Its tests use Catch2.
- `bindings/pyddz.cpp` wraps it as the Python module `pyddz` (`analyze`, `win_rate`, `legal_moves`, `random_deal`, `apply_move`, `evaluate_hand`).
- `server/` is the FastAPI app (`app/main.py`). It loads `pyddz` from `build/bindings/`; if the module has not been built it falls back to a mock engine that returns random moves, and `/health` reports which one is active.
- `web/index.html` is the whole front end. It talks to `http://localhost:8000`.

In the page: "新游戏" deals a new hand, "AI建议" asks the engine for a recommended play, "出牌" plays the selected cards, "过牌" passes, the "AI" toggle on a seat hands it to the engine, and "AI 全自动" lets the AI play every seat.

## Build and run

You need CMake 3.16+, a C++17 compiler and Python 3.11+. Run everything from the repository root.

```bash
# 1. Python environment (the CMake build uses whichever python3 is on PATH)
python3 -m venv server/.venv
source server/.venv/bin/activate
pip install fastapi "uvicorn[standard]" pybind11

# 2. Build the engine and the pyddz module into build/
cmake -S . -B build
cmake --build build -j

# 3. Start the server
cd server
uvicorn app.main:app --port 8000
```

Then open <http://localhost:8000> (the server returns `web/index.html` at `/`). Opening `web/index.html` straight from disk also works while the server is running, because CORS is open.

The default configuration fetches Catch2 for the C++ tests, which needs network access. To skip the C++ tests, configure with `cmake -S . -B build -DDDZ_BUILD_TESTS=OFF`.

## Tests

```bash
# C++ engine tests (from the repository root, after building)
ctest --test-dir build --output-on-failure

# API tests, which run against the mock engine
cd server
pip install pytest httpx
pytest
```

## Layout

| Path | What is in it |
| --- | --- |
| `engine/` | C++ engine: `include/doudizhu/`, `src/`, `tests/` |
| `bindings/` | pybind11 module `pyddz` |
| `server/` | FastAPI app in `app/` (`main.py`, `engine_wrapper.py`, `models.py`, `utils.py`), tests in `tests/` |
| `web/` | Single-page browser UI |
| `bench/` | Benchmark scratch directory (currently empty) |
| `CMakeLists.txt` | Top level: adds `engine/` and `bindings/` |

## Status

A working prototype: engine, bindings, API and browser page all run together. The server's `pyproject.toml` lists the dependencies, but its build backend entry does not work, so install the packages with `pip` as above rather than installing the project itself.

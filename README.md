# proxyliveview

Qt5 desktop dashboard for a local LLM proxy (`llmproxy`). Polls `/stats` and `/metrics`
and shows live request/token throughput, a rolling decode tok/s graph with local
extrema annotations, a live request-flow canvas, engine state, recent requests, and
top-10 words from the last 10 logged prompts/responses.

## Build

```sh
cmake -B build
cmake --build build
```

Requires Qt5 (Widgets, Network) and CMake.

## Run

```sh
./build/proxyliveview
```

Defaults to `http://localhost:8181`.

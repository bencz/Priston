# Job system

`src/core/jobs/JobSystem.{h,cpp}` (`Priston::Jobs`, in `PristonEngineCore`) is
the process's single pool of CPU worker threads. Engine code that runs work in
parallel or in the background submits jobs to it instead of creating threads.
Threads with a fixed role (network send/receive, media decode, the frame
metrics writer, the [frame thread](render-pipeline.md#thread-ownership-and-parallel-work-constraints)
that finishes and presents frames, server threads) keep their own threads.

## Pool

`JobSystem::Instance()` creates the pool on first use: `max(1, hardware threads
- 2)` workers, leaving a core each to the game thread and to the render/driver
work. One mutex guards three FIFO queues; a worker takes the oldest job of the
highest priority:

| Priority | Use |
|---|---|
| `Frame` | Work a frame waits for (`ParallelFor`'s default) |
| `Normal` | Asynchronous preparation the game will soon need (asset textures) |
| `Background` | Long work whose result can come later (mesh level-of-detail generation) |

## Jobs, dependencies and waiting

`Submit(work, priority, dependencies)` returns a `JobHandle`. A job whose
dependencies have not all completed is held and queued when the last one
completes; an empty handle or a completed job counts as completed. A job
completes when its work returns or throws; `Wait(handle)` rethrows the
exception. A thread in `Wait` runs queued jobs (highest priority first) until
its job completes, so a job may submit and wait for other jobs, and every
worker may be waiting at once without deadlock: `Submit` also wakes waiting
threads. `Wait(handle, false)` keeps the thread for its own work once the job
completes: it runs queued jobs only while no worker is free to take them (a
worker that takes a job and leaves none free wakes such waiters), so the queue
never stalls behind long background jobs.

`ParallelFor(count, body, priority)` runs `body(index)` for every index below
`count`. It submits `min(count - 1, workers)` helper jobs that, like the calling
thread, take indices from a shared counter; the caller then waits for the
helpers (running other queued jobs meanwhile). Every index runs once; the first
exception is rethrown after all ran. It works from any thread, a worker
included.

## Shutdown

The pool is a function-local static: at process exit its destructor drops the
queued jobs (marking them completed), lets each worker finish its current job
and joins the workers. `JobSystem::Alive()` is false before the first
`Instance()` and after shutdown; an owner destroyed after the pool (a static
renderer) checks it instead of waiting. Owners whose jobs reference them wait
for those jobs before their own destruction:

- `MeshLodJobs` (`render/scene/MeshLod.cpp`) constructs the pool first, so it is
  destroyed before the pool, and cancels outstanding level generation then.
- `AssetTexturePreparation` cancels and waits for its jobs in its destructor.

## Users

| Work | Priority | Notes |
|---|---|---|
| Mesh level-of-detail generation (`SubmitMeshLods`) | `Background` | One job per request; its batch groups spread with `ParallelFor` (`BuildMeshLods` with one worker stays on the calling thread) |
| Asset texture preparation (`AssetTexturePreparation`) | `Normal` | One job per texture; a cancelled generation's jobs skip their work |
| World pass recording (`ParallelPasses`, CompleteWorld) | `Frame` | One job per pass with the pass dependencies; the calling thread waits without help for the color replay's inputs when a worker is free for every pass, then records the replay |

## Tests

`job-system` (`tests/JobSystemTests.cpp`) checks dependency order (a chain and
a diamond, and completed or empty dependencies), that `ParallelFor` runs every
index once, exception propagation from jobs and `ParallelFor`, nested
submission and waiting from every worker at once, that with every worker
held one released worker takes frame work before background work queued
earlier, and that a wait without help runs a job no worker can take.

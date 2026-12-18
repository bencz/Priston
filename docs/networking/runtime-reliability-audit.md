# Network Runtime Reliability Audit

## Scope

This audit follows the interactive client/server path used by character actions,
NPC clicks, shops and quests. It covers the native portability layer, the
legacy `smWINSOCK` workers, outbound buffering and the NPC dispatch gates.

The visible diagnostic `127.0.0.1 Recv TimeOut Message` does not mean that a
local TCP packet took seconds to cross the loopback interface. It is emitted by
`smCheckWaitMessage()` when an `FD_READ` notification is still pending while
the receive worker reports itself asleep. The function is a recovery path for
a missed wakeup.

## Runtime path

### Receive

```text
socket becomes readable
  -> WSAAsyncSelect (smSelectSocketMessages; a portable monitor off Windows) posts WSA_READ
  -> window procedure calls smWINSOCK::mesReceve(FD_READ)
  -> receive worker is assigned or woken
  -> recv() assembles the size/code framed packet
  -> worker queues it and posts SWM_RECVSUCCESS when the queue was empty
  -> main thread drains the queue into RecvPlayData() / RecvMessage()
```

`smCheckWaitMessage()` periodically retries the first half of this path. On the
client it is called by `WM_TIMER`; on the server it is only called on selected
timer ticks. A missed wake therefore becomes a visible, coarse delay even on
`127.0.0.1`.

### Send

Each connection has one in-flight `smSendState` buffer. A send worker drains
that buffer. If it is occupied, important sends wait in the connection's own
queue, and the buffer takes them, as many as fit, once it has gone out; the
decision is taken under the send lock, so the encryption sequence and gameplay
commands leave in order.

### NPC interaction

```text
click NPC
  -> client evaluates local wPlayClass quest rules
  -> client sends the normal attack/damage packet with NPC interaction state
  -> server enters the NPC branch of rsRecvAttackData_Old()
  -> server sends the service response selected by the NPC script
  -> client opens the shop, trainer, warehouse, quest or event UI
```

The protocol currently overloads a combat packet for interaction. That is
historical design debt, but the present fixes keep its behavior intact.

## Confirmed failure modes and corrections

| Severity | Failure | User-visible effect | Correction |
|---|---|---|---|
| Critical | A worker could publish `Sleep=TRUE`, receive `ResumeThread`, and only then suspend itself. The early resume was lost. | Repeated `Recv TimeOut Message`, delayed packet dispatch and NPC clicks that appear to do nothing. | The portable thread state now retains one early wake and consumes it at the worker's next cooperative suspension. |
| Critical | The async socket monitor polled an old registration snapshot. After `recv()` rearmed `FD_READ`, the old result could mark it reported again and suppress the next notification. | Traffic only progressed when the periodic recovery path ran. | Each registration/rearm has a revision; stale poll results are discarded. |
| Critical | `PacketSendQue` selected a ring slot solely from a rolling cursor and overwrote it even when it still contained another packet. | Silent command loss under bursts, including NPC/service responses. | Push scans for a real free slot and reports failure when the bounded queue is full. |
| Critical | The encrypted send counter advanced before knowing whether `Send()` accepted the packet. | A rejected enqueue created a sequence gap and subsequent encrypted traffic could desynchronize. | The counter advances only after direct send or enqueue succeeds. |
| High | On the portable build, a nonblocking `send()` returning `EAGAIN` immediately retried in a tight loop. | High CPU use and starvation of the game/server main thread under backpressure. | The worker retries every millisecond until the socket takes the rest (on every platform: sleeping there left a partly sent buffer for another `Send` or the 800 ms check). |
| Critical | On Windows the workers still used `SuspendThread`/`ResumeThread`, so the early wake above was lost there; and a worker with part of a buffer left slept holding it. | Under bursts, a socket's data waited for the 800 ms check (the transport tests stalled). | Every transport worker sleeps on a signal of its own that keeps an early wake; a partly sent buffer keeps the worker sending. |
| High | After one `FD_READ` no other is posted until the next `recv`; a client receive worker could sleep with its socket buffer full and no notification to come. | Replies stopped until more traffic or a reconnect. | The client receive worker also wakes every 50 ms and reads what `FIONREAD` reports. |
| High | Every received packet blocked its worker in `SendMessage` until the main thread handled it, and every send went out alone. | Receive workers idle behind the main thread; one `send` a packet. | Packets join a receive queue the window drains in arrival order (an `FD_CLOSE` drains it first); queued sends share a `send` (2,400 packets in about 340). |
| High | Client quest dispatch had one global five-second gate shared by every NPC. | Clicking another NPC during the gate skipped its local quest handler. | Debounce is per NPC serial and reduced to 500 ms. |
| High | Server NPC dispatch reused `dwLastAttackTime` and a 1.5 second delay. | Combat or a previous NPC could suppress an unrelated NPC service. | NPC interaction has a separate per-player, per-NPC 300 ms debounce. |

The character attribute buttons are local operations. Their apparent network
latency was evidence that the client main thread was being starved or delayed
by the broken I/O recovery cycle; the attribute operation itself does not wait
for a server acknowledgement.

## Ricarten quest behavior

`ricarden-master.npc` is both a skill master and local quest class `1003`.
Class `1003` calls the level-55 Tempskron quest logic. That quest window only
opens when its level, previous quest, active quest and quest-log conditions are
satisfied. The server also returns `smTRANSCODE_SKILL_MENU`; `sinSkillMaster()`
will not replace an already active quest/help window.

This distinction matters during verification: an eligible character should
see the quest window immediately, while an ineligible character may correctly
see the trainer. Neither case should wait for a timeout recovery.

## Validation

- Native client and server targets compile with the corrected implementation.
- The deterministic early-resume test reproduces the legacy publish/wake/sleep
  ordering and verifies that the wake is retained.
- The early-resume test passes 1,000 consecutive iterations.
- `git diff --check` reports no whitespace errors.

The MinGW build cannot currently be configured on this machine because the
Windows-target Zlib library is absent. CMake stops during dependency discovery,
before compiling any modified source.

## Remaining architectural risks

These items were found during the review but require a staged transport
replacement rather than another isolated patch:

1. Worker coordination still uses public integer flags such as `Sleep`,
   `Sucess` and `NewData`. They should become state owned under a mutex or
   atomics with an explicit condition-variable protocol.
2. Receive workers call synchronous `SendMessage()` into the main window. A
   long frame or server tick blocks that worker. Completed packets should move
   into a bounded multi-producer queue that the main loop drains with a time or
   item budget.
3. The send queue is bounded and now fails safely, but many historical callers
   ignore a false return. Gameplay sends need an explicit reliability policy:
   disconnect/resync for stateful traffic and coalescing for replaceable
   position updates.
4. NPC interaction still shares the damage opcode. A dedicated request with
   interaction ID, NPC serial and response ID would make deduplication,
   tracing and retries unambiguous.
5. The socket monitor scans registrations every 8 ms. That is already larger
   than a 144 Hz frame budget of 6.94 ms. It should use one blocking poll set
   and wake immediately when registrations change.
6. There is no end-to-end latency telemetry. Queue depth, enqueue rejection,
   socket-would-block count, recovery count and request/response latency need
   p50/p95/p99 counters tagged by connection and opcode.

## Performance acceptance targets

For the 144 FPS objective, use these as transport acceptance gates on a local
client/server soak test:

- zero timeout recoveries and zero dropped reliable packets;
- p99 input-to-local-UI update below one frame (6.94 ms);
- p99 local NPC request-to-response below two frames (13.89 ms);
- no busy-loop worker and no sustained growth of the send queue;
- stable packet ordering and encryption sequence during burst traffic;
- main-thread network dispatch kept within a measured per-frame budget.

The next transport phase should begin with telemetry and a replayable NPC/stat
interaction soak test. Those measurements will show whether the next limit is
main-thread dispatch, server tick work or the socket monitor, and will prevent
network changes from being judged only by visual symptoms.

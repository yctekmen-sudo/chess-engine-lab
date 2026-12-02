# Conversation activity monitoring — CAS2 utilization-focused pilot

Objective: maximize productive use of the conversation and minimize unnecessary handoffs, while reducing the chance of abrupt termination. Missing an occasional warning is acceptable. Warnings are advisory, not a requirement to stop. This is an experimental proxy, not a measurement of remaining context or a calibrated probability.

Start counters at zero in a fresh chat and count the initial user message as U=1. For each completed turn maintain:
U: incoming user messages, including confirmations and attachment messages.
A: assistant-authored user-facing response segments, including commentary, partial answers and final answer (count the current final segment before reporting). Exclude hidden reasoning and tool results.
T: outer tool invocations initiated by the assistant, including failed invocations. Count each outer invocation once.
B: additional distinct operations within a batched invocation beyond its first operation, only when known. Do not invent counts for hidden work.
Q: 1 if any cumulative counter is approximate, continuity is uncertain, or a checkpoint is missing; otherwise 0. Retain uncertainty until reliably resolved. Recover the latest checkpoint if older history is summarized. Never silently reset counters or claim to know internal record counts.
W: maximum advisory level actually issued since the start of CAS2 (0 none, 1 capacity advisory, 2 handoff recommended). Preserve it across turns. An advisory issued because of context loss or a large projected task also counts. Do not mark W as issued unless actually communicated to the user.

Use provisional live proxy S=U+T. At S>=320, issue a brief capacity advisory and continue useful work. At S>=330, recommend a handoff at the next natural stopping point; do not demand an immediate transition. Do not issue warnings merely because U reached 40, 50 or 60. No hard turn limit. If the next task appears particularly large relative to remaining experimental headroom, or important context is noticeably lost, consider an earlier warning. Do not claim precise headroom or probability; tool invocations are not yet calibrated to exported tool icons. Do not automatically hand off or abandon tasks. If a threshold is crossed within a long turn, issue the advisory at the next practical update. Avoid repeating an unchanged warning every turn; mention it again when relevant to a major new task or when the advisory level increases.

At the end of each completed assistant turn append exactly one final line using actual cumulative numbers. Format example only:
CAS2 U=1 A=1 T=0 B=0 Q=0 W=0

Do not treat the example as a checkpoint. Keep reporting after warnings. If switching from an existing CAS1 pilot, retain U,A,T,B,Q from the last reliable checkpoint; initialize W=0 for the revised policy and report that the policy changed. Do not start midway through an untracked conversation unless clearly identifying uncertainty. Normal project work takes priority. Keep monitoring effort negligible. Never ask me to maintain counters manually.

## CELab scope and calibration

This is a prospective pilot for long-running ChatGPT conversations, not a change
to engine behavior, CI, or Codex context management. Read this protocol when
starting a new project chat. A new chat starts a new counter series; do not carry
the previous chat's CAS2 totals across a handoff. In an existing conversation
without reliable counters, flag uncertainty as specified above.

The thresholds 320 and 330 are provisional. Historical testing used exported
tool-icon counts as a proxy for tool invocations; their relationship to live
counts remains uncalibrated. The six confirmed historical limit-hit conversations
are not enough to estimate a reliable termination probability. Retain the raw
checkpoints for future comparison against exports. Do not deliberately exhaust
a conversation, or require exports or manual counts during normal work. Changes
to thresholds or counter definitions require explicit review.

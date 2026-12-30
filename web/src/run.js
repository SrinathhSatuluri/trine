// Turns one exported run into something that can be drawn at any moment.
// Engine events: [time, kind, backup, entry].
const WRITE = 0,
  DROP = 1,
  STORE = 2,
  SAVED = 3;

const RESEND_INTERVAL = 20;
export const FAILOVER_DELAY = 10;

export function readRun(raw, rule) {
  const run = {
    seed: raw.s,
    crashAt: raw.c,
    end: raw.c + FAILOVER_DELAY + 26,
    promoted: raw.o[rule][2],
    saved: raw.o[rule][0],
    recovered: raw.o[rule][1],
    // Time each entry (from 1) reached a place. Missing means never.
    wrote: [],
    told: [],
    held: [[], []],
    packets: [],
  };
  const fill = (list, upTo, at) => {
    for (let n = list.length || 1; n <= upTo; n++) list[n] = at;
  };

  for (let i = 0; i < raw.e.length; i += 4) {
    const [at, kind, who, n] = raw.e.slice(i, i + 4);
    if (kind === WRITE) {
      fill(run.wrote, n, at);
      if (rule === 0) fill(run.told, n, at);
    } else if (kind === DROP) {
      run.packets.push({ kind: "drop", from: at, to: at + 14, who, n });
    } else if (kind === STORE) {
      // The export has arrivals only, so take the latest send that could have made it.
      let sent = run.wrote[n];
      const resend = Math.floor((at - 1) / RESEND_INTERVAL) * RESEND_INTERVAL;
      if (resend > sent) sent = resend;
      fill(run.held[who], n, at);
      run.packets.push({ kind: "send", from: Math.min(sent, at - 3), to: at, who, n });
    } else if (kind === SAVED && rule) {
      const holder = [0, 1]
        .filter((b) => run.held[b][n] !== undefined)
        .sort((a, b) => run.held[a][n] - run.held[b][n])[0];
      const from = Math.max(run.held[holder]?.[n] ?? at - 4, at - raw.d);
      run.packets.push({ kind: "ack", from: Math.min(from, at - 3), to: at, who: holder ?? 0, n });
      fill(run.told, n, at);
    }
  }
  run.steps = tell(run, rule);
  return run;
}

const edits = (n) => `${n} ${n === 1 ? "edit" : "edits"}`;
const span = (a, b) => (a === b ? `Edit ${a} is` : `Edits ${a} to ${b} are`);

// The run as a handful of steps, each with a moment to stop at and a caption.
function tell(run, rule) {
  const steps = [];
  const add = (at, text) => {
    if (at < run.crashAt) steps.push({ at, text });
  };
  const has = (b, at) => run.held[b].filter((t) => t <= at).length;

  add(
    run.wrote[1] + 5,
    rule
      ? "You make an edit. The main server stores it and sends a copy to each backup."
      : "You make an edit. The main server stores it and tells you it is saved right away.",
  );

  if (rule) {
    // The first promise shows the rule. The last one is what the crash puts at risk.
    const last = run.told.length - 1;
    for (const n of new Set([1, last])) {
      const at = run.told[n];
      if (at === undefined) continue;
      const holders = [0, 1].filter((b) => run.held[b][n] <= at).map((b) => `Backup ${b + 1}`);
      add(
        at + 4,
        `The main server and ${holders.join(" and ")} ${holders.length > 1 ? "all" : "both"} have edit ${n}, so you are told it is saved.`,
      );
    }
  }

  // Prefer a loss after the opening, so it does not talk over the first edit.
  const drops = run.packets.filter((p) => p.kind === "drop"),
    drop = drops.find((p) => p.n > 1) ?? drops[0];
  if (drop)
    add(
      drop.from + 8,
      `The network loses a copy of edit ${drop.n} on its way to Backup ${drop.who + 1}. The main server will try again.`,
    );

  for (let at = 0; at < run.crashAt; at++) {
    const count = [has(0, at), has(1, at)];
    if (Math.abs(count[0] - count[1]) < 2) continue;
    const slow = count[0] < count[1] ? 0 : 1;
    add(
      at + 4,
      `Backup ${slow + 1} is falling behind. It has ${edits(has(slow, at + 4))}, and Backup ${2 - slow} has ${has(1 - slow, at + 4)}.`,
    );
    break;
  }

  steps.sort((a, b) => a.at - b.at);
  steps.push({ at: run.crashAt + 6, text: "<b>The main server dies.</b> One of the backups has to take over." });

  const chosen = run.promoted,
    over = run.crashAt + FAILOVER_DELAY,
    mine = has(chosen, over),
    other = has(1 - chosen, over);
  const why =
    rule === 2 && mine > other
      ? `, because it has the most edits: ${mine}.`
      : mine < other
        ? `, but it was behind. It has only ${edits(mine)}.`
        : `. It has ${edits(mine)}.`;
  steps.push({ at: over + 6, text: `Backup ${chosen + 1} takes over${why}` });

  const lost = run.saved - run.recovered;
  steps.push({
    at: over + 14,
    text: lost
      ? `<b>${span(run.recovered + 1, run.saved)} gone</b>, even though you were told ${lost === 1 ? "it was" : "they were"} saved.${other >= run.saved ? ` Backup ${2 - chosen} had ${lost === 1 ? "it" : "them"}.` : ""}`
      : "Every edit you were told was saved is still there.",
  });
  // Two steps can share a moment. Keep them in order and apart.
  for (let i = 1; i < steps.length; i++) steps[i].at = Math.max(steps[i].at, steps[i - 1].at + 1);
  return steps;
}

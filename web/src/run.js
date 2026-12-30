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
    notes: [],
  };
  const fill = (list, upTo, at) => {
    for (let n = list.length || 1; n <= upTo; n++) list[n] = at;
  };

  for (let i = 0; i < raw.e.length; i += 4) {
    const [at, kind, who, n] = raw.e.slice(i, i + 4);
    if (kind === WRITE) {
      fill(run.wrote, n, at);
      if (rule === 0) fill(run.told, n, at);
      run.notes.push([at, `The main server writes entry ${n}${rule ? "" : " and says it is saved"}.`]);
    } else if (kind === DROP) {
      run.packets.push({ kind: "drop", from: at, to: at + 14, who, n });
      run.notes.push([at + 5, `The network loses entry ${n} on its way to backup ${who + 1}.`]);
    } else if (kind === STORE) {
      // The export has arrivals only, so take the latest send that could have made it.
      let sent = run.wrote[n];
      const resend = Math.floor((at - 1) / RESEND_INTERVAL) * RESEND_INTERVAL;
      if (resend > sent) sent = resend;
      fill(run.held[who], n, at);
      run.packets.push({ kind: "send", from: Math.min(sent, at - 3), to: at, who, n });
      run.notes.push([at, `Backup ${who + 1} now has everything up to entry ${n}.`]);
    } else if (kind === SAVED && rule) {
      const holder = [0, 1]
        .filter((b) => run.held[b][n] !== undefined)
        .sort((a, b) => run.held[a][n] - run.held[b][n])[0];
      const from = Math.max(run.held[holder]?.[n] ?? at - 4, at - raw.d);
      run.packets.push({ kind: "ack", from: Math.min(from, at - 3), to: at, who: holder ?? 0, n });
      fill(run.told, n, at);
      run.notes.push([at, `Two servers have it, so entry ${n} is reported as saved.`]);
    }
  }
  run.notes.sort((a, b) => a[0] - b[0]);
  return run;
}

export function describe(run, at) {
  if (at >= run.crashAt + FAILOVER_DELAY) {
    const lost = run.saved - run.recovered,
      who = `Backup ${run.promoted + 1} takes over.`;
    if (!lost) return `${who} Everything reported as saved is still there.`;
    const what =
      lost === 1 ? `Entry ${run.saved} is gone` : `Entries ${run.recovered + 1} to ${run.saved} are gone`;
    return `${who} <b>${what}</b>, after being reported as saved.`;
  }
  if (at >= run.crashAt) return "<b>The main server dies.</b> Messages already on the way can still land.";
  let text = "Waiting for the first write.";
  for (const [t, note] of run.notes) {
    if (t > at) break;
    text = note;
  }
  return text;
}

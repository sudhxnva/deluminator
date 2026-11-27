"use strict";

const names = {"01": "Lamp 01", "02": "Lamp 02", "03": "Lamp 03", "04": "Lamp 04", tx: "Wand"};
const outcomes = {target_only: "Target only", wrong_only: "Wrong lamp only", both: "Both lamps", multiple: "Multiple lamps",
                  miss: "Miss", inconclusive: "Inconclusive"};
const actions = {baseline: "Recording a quiet baseline…", edges: "Counting GPIO edges…",
                 radio: "Probing the radio link…", stop: "Stopping the wand…"};
const cards = {};
const cardList = document.querySelector("#receivers");
for (const role of ["01", "02"]) {
  const card = document.querySelector("#receiver").content.firstElementChild.cloneNode(true);
  card.querySelector("h2").textContent = names[role];
  cardList.append(card);
  cards[role] = card;
}

const receiverOnly = document.querySelectorAll("[data-receiver-only]");
const buttons = [...document.querySelectorAll("button[data-action]")];
const filter = document.querySelector("#source");
const feedback = document.querySelector("#feedback");
let state;
let pending = false;
let localError = "";
let lastActivity = "";
let lastTrials = "";
let lastTargeting = "";

function put(root, selector, value) {
  root.querySelector(selector).textContent = value;
}

function status(element, label, ready) {
  element.textContent = label;
  element.classList.toggle("ready", ready);
}

function renderActivity() {
  if (!state) return;
  const key = filter.value + JSON.stringify(state.activity);
  if (key === lastActivity) return;
  lastActivity = key;
  const container = document.querySelector("#activity");
  const lines = state.activity.filter((entry) => filter.value === "all" || entry.role === filter.value);
  container.replaceChildren();
  if (!lines.length) container.textContent = "Waiting for serial activity.";
  for (const entry of lines) {
    const row = document.createElement("div");
    row.className = "event";
    for (const value of [new Date(entry.time).toLocaleTimeString(), names[entry.role], entry.text]) {
      const cell = document.createElement("span");
      cell.textContent = value;
      row.append(cell);
    }
    container.append(row);
  }
}

function renderTrials() {
  const key = JSON.stringify(state.trials);
  if (key === lastTrials) return;
  lastTrials = key;
  const container = document.querySelector("#results");
  const totals = document.querySelector("#totals");
  const counts = Object.values(state.counts);
  totals.hidden = !state.trials.length;
  const overlap = state.wand_only ? "multiple" : "both";
  totals.textContent = ["target_only", overlap, "wrong_only", "miss", "inconclusive"]
    .map((kind) => `${outcomes[kind]} ${counts.reduce((sum, count) => sum + (count[kind] || 0), 0)}`)
    .join(" · ");
  container.replaceChildren();
  if (!state.trials.length) {
    container.textContent = "No shots yet.";
    return;
  }
  const table = document.createElement("table");
  const header = table.createTHead().insertRow();
  const evidence = state.wand_only ? "ESP-NOW replies" : "IR seen by";
  for (const label of ["Time", "Aimed at", evidence, "Outcome", "Wand result"]) {
    const cell = document.createElement("th");
    cell.scope = "col";
    cell.textContent = label;
    header.append(cell);
  }
  const body = table.createTBody();
  for (const trial of state.trials) {
    const row = body.insertRow();
    const lamps = trial.acknowledged_lamps ?? trial.receivers;
    const seen = lamps.map((id) => names[String(id).padStart(2, "0")] || `Lamp ${id}`).join(", ");
    const values = [new Date(trial.time).toLocaleTimeString(), "Lamp " + String(trial.target).padStart(2, "0"),
                    seen || "—", outcomes[trial.outcome], trial.wand_result || "Unconfirmed"];
    values.forEach((value, index) => {
      const cell = row.insertCell();
      cell.textContent = value;
      if (index === 3) cell.className = trial.outcome === "target_only" ? "good" : "attention";
    });
  }
  container.append(table);
}

const targetingOutcomes = [
  ["target_only", "Correct"], ["wrong_only", "Incorrect"], ["multiple", "Ambiguous"],
  ["miss", "Missing"], ["inconclusive", "Inconclusive"]
];

function scoredShots(counts) {
  return Object.entries(counts).reduce((sum, [kind, count]) =>
    kind === "inconclusive" ? sum : sum + count, 0);
}

function renderTargeting() {
  const section = document.querySelector("#targeting");
  section.hidden = !state.wand_only;
  if (!state.wand_only) return;
  const key = JSON.stringify(state.targeting_runs);
  if (key === lastTargeting) return;
  lastTargeting = key;
  const container = document.querySelector("#targeting-runs");
  container.replaceChildren();
  for (const [distance, run] of Object.entries(state.targeting_runs)) {
    const heading = document.createElement("h3");
    heading.textContent = `${distance} ft · ${run.scored}/${run.total} scored${run.scored === run.total ? " · Complete" : ""}`;
    const wrapper = document.createElement("div");
    wrapper.className = "table-wrap";
    const table = document.createElement("table");
    table.setAttribute("aria-label", `${distance} ft targeting results`);
    const header = table.createTHead().insertRow();
    for (const label of ["Aimed at", "Scored", ...targetingOutcomes.map(([, title]) => title)]) {
      const cell = document.createElement("th");
      cell.scope = "col";
      cell.textContent = label;
      header.append(cell);
    }
    const body = table.createTBody();
    for (const [lamp, counts] of Object.entries(run.counts).sort()) {
      const row = body.insertRow();
      const values = [names[lamp], `${scoredShots(counts)}/${run.shots_per_lamp}`,
                      ...targetingOutcomes.map(([kind]) => counts[kind] || 0)];
      for (const value of values) row.insertCell().textContent = value;
    }
    wrapper.append(table);
    container.append(heading, wrapper);
  }
}

function render() {
  status(document.querySelector("#service"), "Monitor online", true);
  for (const element of receiverOnly) element.hidden = state.wand_only;
  for (const [role, card] of Object.entries(cards)) {
    const device = state.devices[role];
    if (!device) continue;
    status(card.querySelector(".device-status"), device.ready ? "Connected" :
           device.port ? "Waiting for firmware" : "USB disconnected", device.ready);
    put(card, ".device-port", device.port || "Connect this receiver over USB");
    for (const metric of ["frames", "discoveries", "rejected"]) put(card, "." + metric, device[metric]);
    put(card, ".last-session", device.last_session ?? "—");
    put(card, ".edges", device.edges ? `${device.edges.count} in 5 sec · ${device.edges.level}` : "—");
    put(card, ".radio", device.radio || "—");
    const error = card.querySelector(".device-error");
    error.textContent = device.error || "";
    error.hidden = !device.error;
  }
  const tx = state.devices.tx;
  const lamp01 = state.devices["01"];
  const lamp02 = state.devices["02"];
  const wireless = lamp01?.ready && lamp01.gateway && !tx.ready;
  status(document.querySelector("#wand"), tx.ready ? "Transmitter connected by USB" :
         wireless ? "Wireless via Lamp 01" :
         tx.error ? "Receiver firmware on wand port" :
         tx.port ? "Waiting for wand firmware" : "Connect the wand by USB", tx.ready || wireless);
  const receiversReady = lamp01?.ready && lamp02?.ready;
  const anyReceiverReady = lamp01?.ready || lamp02?.ready;
  const run = state.targeting_runs[state.targeting_distance];
  const runActive = run && run.scored < run.total;
  for (const button of buttons) {
    const action = button.dataset.action;
    if (/^0[1-4]$/.test(action)) button.hidden = !state.shot_actions.includes(action);
    const isShot = state.shot_actions.includes(action);
    const ready = state.wand_only ? tx.ready : isShot ? receiversReady && (tx.ready || wireless) :
      action === "stop" ? tx.ready : anyReceiverReady;
    const distanceAction = action.startsWith("targeting-");
    const alreadyRun = distanceAction && (runActive || state.targeting_runs[action.split("-")[1]]);
    const lampDone = isShot && run && scoredShots(run.counts[action]) >= run.shots_per_lamp;
    button.disabled = pending || !!state.action || !ready || !!alreadyRun || !!lampDone;
  }
  const message = localError || state.error || tx.error;
  let actionText = actions[state.action] || "";
  if (state.shot_actions.includes(state.action)) {
    if (state.seconds_left > 0) {
      actionText = `Aim at ${names[state.action]} · ${state.seconds_left}s`;
    } else {
      actionText = state.seconds_left === 0 ? "Waiting for the wand result…" :
        state.wand_only ? "Checking the wand…" : `Aim at ${names[state.action]} for the shot.`;
    }
  }
  const feedbackText = message || actionText;
  if (feedback.textContent !== feedbackText) feedback.textContent = feedbackText;
  feedback.classList.toggle("error", !!message);
  const baseline = document.querySelector("#baseline");
  baseline.hidden = !state.baseline;
  if (state.baseline) {
    const {frames, discoveries} = state.baseline;
    const results = Object.keys(frames).map((lamp) =>
      `${names[lamp]}: ${frames[lamp]} frames, ${discoveries[lamp]} valid`);
    baseline.textContent = "Last baseline · " + results.join(" · ");
  }
  renderTargeting();
  renderTrials();
  renderActivity();
}

async function refresh() {
  try {
    const response = await fetch("/state");
    if (!response.ok) throw new Error("Monitor unavailable");
    state = await response.json();
    render();
  } catch {
    status(document.querySelector("#service"), "Monitor offline", false);
    for (const button of buttons) button.disabled = true;
  }
}

filter.addEventListener("change", renderActivity);
for (const button of buttons) {
  button.disabled = true;
  button.addEventListener("click", async () => {
    pending = true;
    localError = "";
    render();
    try {
      const response = await fetch("/action/" + button.dataset.action, {method: "POST"});
      const result = await response.json();
      localError = result.error || "";
    } catch {
      localError = "Could not reach the monitor.";
    } finally {
      pending = false;
      await refresh();
    }
  });
}
async function update() {
  await refresh();
  setTimeout(update, 400);
}
update();

// ESPHome renders the rows. Read each state over ordinary HTTP so the page
// works on networks that interrupt long-lived event streams.
const rows = document.querySelectorAll("#states tbody tr[data-domain]");
const readers = [];

const heading = document.querySelector("h1");
if (heading) {
  const model = "RAMAX RPG-722S";
  document.title = heading.textContent = model;
  const header = document.createElement("header");
  header.id = "device-identity";
  const macLine = document.createElement("p");
  const aliasLine = document.createElement("p");
  heading.replaceWith(header);
  header.append(heading, macLine, aliasLine);
  const form = document.createElement("form");
  form.id = "device-alias";
  form.innerHTML = `
    <label for="alias-input">Device alias</label>
    <input id="alias-input" name="alias" maxlength="96" autocomplete="off" disabled>
    <button type="submit" disabled>Save</button><output aria-live="polite"></output>`;
  header.after(form);
  const input = form.elements.alias;
  const button = form.querySelector("button");
  const feedback = form.querySelector("output");
  let edited = false, saving = false, revision = 0;

  async function showIdentity(response, request) {
    if (!response.ok) throw new Error();
    const alias = await response.text();
    const mac = response.headers.get("X-Device-MAC");
    if (!mac) throw new Error();
    if (request !== revision) return;
    macLine.textContent = mac;
    aliasLine.textContent = alias;
    document.title = [alias, model, mac].filter(Boolean).join(" · ");
    if (!edited || saving) input.value = alias;
    input.disabled = button.disabled = response.headers.get("X-Alias-Writable") !== "1";
  }

  async function refreshIdentity() {
    if (saving) return;
    const request = ++revision;
    try {
      await showIdentity(await fetch("/device/alias", {cache: "no-store", signal: AbortSignal.timeout(5000)}), request);
    } catch {
      if (request === revision) input.disabled = button.disabled = true;
    }
  }
  readers.push(refreshIdentity);
  // A newly opened background tab needs its device title before it is selected.
  if (document.hidden) refreshIdentity();
  input.addEventListener("input", () => {
    edited = true;
    feedback.textContent = "";
    input.setCustomValidity(new TextEncoder().encode(input.value.trim()).length > 96 ? "Use at most 96 UTF-8 bytes." : "");
  });
  form.addEventListener("submit", async event => {
    event.preventDefault();
    if (saving || button.disabled || !form.reportValidity()) return;
    saving = input.disabled = button.disabled = true;
    const request = ++revision;
    feedback.textContent = "Saving…";
    try {
      const response = await fetch("/device/alias", {method: "POST", body: new URLSearchParams({alias: input.value.trim()}),
        signal: AbortSignal.timeout(5000)});
      await showIdentity(response, request);
      edited = false;
      feedback.textContent = "Saved";
    } catch {
      feedback.textContent = "Save not confirmed.";
    } finally {
      saving = false;
      if (button.disabled) await refreshIdentity();
    }
  });
}

const haProtectionControls = new Set(["High Temperature Protection", "Sustained Power Protection",
  "Protection Temperature Limit", "Protection Power Limit", "Protection Power Duration", "Unlock Protection"]);
for (const row of rows) {
  const { domain, device, name } = row.dataset;
  if (haProtectionControls.has(name)) {
    row.remove();
    continue;
  }
  const path = "/" + [domain, device, name].filter(Boolean).map(encodeURIComponent).join("/");
  const stateCell = row.cells[1];
  const control = row.querySelector("button, select");
  let revision = 0;
  let sending = false;
  let nextAction;
  stateCell.textContent = "…";
  if (control) {
    control.disabled = true;
    control.setAttribute("aria-label", name);
  }

  async function readState() {
    if (sending) return;
    const request = ++revision;
    try {
      const response = await fetch(path, { cache: "no-store", signal: AbortSignal.timeout(5000) });
      if (!response.ok) throw new Error(response.statusText);
      const data = await response.json();
      if (request !== revision) return;
      stateCell.textContent = data.state;
      if (domain === "switch") {
        nextAction = data.value ? "turn_off" : "turn_on";
        control.textContent = data.value ? "Turn off" : "Turn on";
      }
      if (domain === "select") control.value = data.value;
      if (control) control.disabled = false;
    } catch {
      if (request !== revision) return;
      stateCell.textContent = "Unavailable";
      if (control) control.disabled = true;
    }
  }
  readers.push(readState);

  async function send(action) {
    if (sending || control.disabled) return;
    sending = true;
    revision++;
    control.disabled = true;
    stateCell.textContent = "…";
    try {
      const response = await fetch(path + "/" + action, {
        method: "POST", signal: AbortSignal.timeout(5000)
      });
      if (!response.ok) throw new Error(response.statusText);
    } catch {
      stateCell.textContent = "Command not confirmed";
      return;
    } finally {
      sending = false;
    }
    await readState();
  }

  if (domain === "switch") {
    control.addEventListener("click", () => send(nextAction));
  } else if (domain === "select") {
    control.querySelector('option[value=""], option:empty')?.remove();
    control.addEventListener("change", () => send("set?" + new URLSearchParams({ option: control.value })));
  }
}


const protectionPanel = document.createElement("section");
protectionPanel.id = "protection";
protectionPanel.innerHTML = `
  <h2>Configuration</h2>
  <h3>Protection</h3>
  <table aria-label="Protection status"><thead><tr><th>Name</th><th>State</th></tr></thead><tbody></tbody></table>
  <form data-group="temperature">
    <label class="protection-toggle"><input type="checkbox" name="enabled"> High temperature cutoff</label>
    <label>Temperature (°C)<input type="number" name="limit" min="1" max="82" step="1" required></label>
    <button type="submit">Apply</button><output aria-live="polite"></output>
  </form>
  <form data-group="power">
    <label class="protection-toggle"><input type="checkbox" name="enabled"> Sustained power cutoff</label>
    <label>Power (W)<input type="number" name="limit" min="1" max="4000" step="1" required></label>
    <label>Duration (s)<input type="number" name="seconds" min="5" max="300" step="5" required></label>
    <button type="submit">Apply</button><output aria-live="polite"></output>
  </form>
  <p hidden></p>`;
const protectionRows = protectionPanel.querySelector("tbody");
for (const row of rows) {
  if (["Protection Locked", "Protection Status", "Last Protection Trip"].includes(row.dataset.name)) {
    row.cells[2].remove();
    protectionRows.append(row);
  }
}
document.querySelector("#states").after(protectionPanel);

async function readProtection() {
  const response = await fetch("/protection/settings", {cache: "no-store", signal: AbortSignal.timeout(5000)});
  if (!response.ok) throw new Error("Settings unavailable");
  return response.json();
}

function syncProtectionFields(form) {
  const {enabled, limit, seconds} = form.elements;
  limit.disabled = enabled.disabled;
  limit.required = enabled.checked || Boolean(seconds?.value);
  if (seconds) {
    seconds.disabled = enabled.disabled;
    seconds.required = enabled.checked || Boolean(limit.value);
  }
}

const protectionForms = [...protectionPanel.querySelectorAll("form")];
for (const form of protectionForms) {
  const {enabled, limit, seconds} = form.elements;
  const apply = form.querySelector("button");
  const feedback = form.querySelector("output");
  enabled.disabled = apply.disabled = true;
  syncProtectionFields(form);
  form.addEventListener("input", () => {
    form.dataset.edited = "yes";
    feedback.textContent = "";
    syncProtectionFields(form);
  });
  form.addEventListener("submit", async event => {
    event.preventDefault();
    if (apply.disabled || !form.reportValidity()) return;
    form.dataset.saving = "yes";
    apply.disabled = enabled.disabled = true;
    syncProtectionFields(form);
    feedback.textContent = "Saving…";
    try {
      const body = new URLSearchParams({group: form.dataset.group, enabled: enabled.checked ? "1" : "0"});
      body.set("limit", limit.value);
      if (seconds) body.set("seconds", seconds.value);
      const response = await fetch("/protection/settings", {method: "POST", body, signal: AbortSignal.timeout(5000)});
      if (!response.ok) throw new Error(response.status === 400 ? "Check the entered values." : "Settings not saved.");
      const {ticket} = await response.json();
      let confirmed = false;
      for (let attempt = 0; attempt < 8; attempt++) {
        await new Promise(resolve => setTimeout(resolve, 200));
        const actual = await readProtection();
        if (actual.completed !== ticket) continue;
        if (!actual.ok) throw new Error("Storage write failed.");
        confirmed = true;
        break;
      }
      if (!confirmed) throw new Error("Save not confirmed.");
      feedback.textContent = "Saved";
    } catch (error) {
      feedback.textContent = error.message;
    } finally {
      delete form.dataset.edited;
      delete form.dataset.saving;
      await updateProtection();
    }
  });
}

let lastProtectionSettings;
async function updateProtection() {
  let state;
  try { state = await readProtection(); } catch { state = null; }
  if (state) lastProtectionSettings = state;
  for (const form of protectionForms) {
    if (form.dataset.saving) continue;
    const {enabled, limit, seconds} = form.elements;
    const thermal = form.dataset.group === "temperature";
    enabled.disabled = form.querySelector("button").disabled = !state?.available;
    if (lastProtectionSettings && !form.dataset.edited) {
      const saved = lastProtectionSettings;
      enabled.checked = Boolean(thermal ? saved.thermal : saved.power);
      limit.value = (thermal ? saved.temperature : saved.watts) || "";
      if (seconds) seconds.value = saved.seconds || "";
    }
    syncProtectionFields(form);
  }
  const notice = protectionPanel.querySelector("p");
  notice.textContent = !state?.available ? "Protection settings unavailable." :
      state.locked && state.release !== -99 ? "Locked. Release at " + state.release + " °C or below using Home Assistant or three short presses on the plug." :
      state.locked ? "Locked. Check the load, then unlock in Home Assistant or press the plug button three times." : "";
  notice.hidden = !notice.textContent;
}
readers.push(updateProtection);

async function refresh() {
  if (!document.hidden) {
    // The ESP8266 has a small pool of HTTP connections.
    for (const read of readers) await read();
  }
  setTimeout(refresh, 5000);
}
refresh();

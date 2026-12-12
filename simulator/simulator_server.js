"use strict";

const http = require("http");
const fs = require("fs");
const path = require("path");
const { execFile, spawn } = require("child_process");

const host = "127.0.0.1";
// Separate from the retired HTML mock-up server on port 8765.
const port = 8766;
const root = __dirname;
const executable = path.join(root, "build", "arcton_sim.exe");
const dashboard = path.join(root, "dashboard.html");
const csvFile = path.join(root, "build", "dashboard-latest.csv");
const scenarios = new Set(["normal", "load-step", "sensor-fault", "driver-fault", "power-cycle"]);
let liveChild = null;
let liveBuffer = "";
let liveWaiters = [];

function reply(response, status, type, body) {
  response.writeHead(status, {
    "Content-Type": type,
    "Cache-Control": "no-store",
    "X-Content-Type-Options": "nosniff"
  });
  response.end(body);
}

function parseCsv(text) {
  const lines = text.trim().split(/\r?\n/);
  if (lines.length < 2) return [];
  const keys = lines[0].split(",");
  return lines.slice(1).map((line) => {
    const values = line.split(",");
    return Object.fromEntries(keys.map((key, index) => [key, values[index]]));
  });
}

function runScenario(url, response) {
  const scenario = url.searchParams.get("scenario") || "normal";
  const duration = Number(url.searchParams.get("duration") || "100");
  if (!scenarios.has(scenario) || !Number.isFinite(duration) || duration < 1 || duration > 3600) {
    reply(response, 400, "application/json", JSON.stringify({ error: "Invalid scenario or duration" }));
    return;
  }
  execFile(executable, ["--scenario", scenario, "--duration", String(duration), "--csv", csvFile],
    { windowsHide: true, timeout: 30000 }, (error, stdout, stderr) => {
      let rows = [];
      try { rows = parseCsv(fs.readFileSync(csvFile, "utf8")); } catch (_) { /* reported below */ }
      const exitCode = error && typeof error.code === "number" ? error.code : 0;
      reply(response, 200, "application/json", JSON.stringify({
        passed: !error,
        exitCode,
        stdout: stdout.trim(),
        stderr: stderr.trim(),
        rows
      }));
    });
}

function runAll(response) {
  execFile(executable, ["--all"], { windowsHide: true, timeout: 30000 },
    (error, stdout, stderr) => {
      reply(response, 200, "application/json", JSON.stringify({
        passed: !error,
        stdout: stdout.trim(),
        stderr: stderr.trim()
      }));
    });
}

function stopLive() {
  if (liveChild) liveChild.kill();
  liveChild = null;
  liveBuffer = "";
  liveWaiters.splice(0).forEach(({ reject, timer }) => { clearTimeout(timer); reject(new Error("Simulator restarted")); });
}

function acceptLiveLine(line) {
  const waiter = liveWaiters.shift();
  if (!waiter) return;
  clearTimeout(waiter.timer);
  try { waiter.resolve(JSON.parse(line)); }
  catch (error) { waiter.reject(error); }
}

function waitLiveLine() {
  return new Promise((resolve, reject) => {
    const item = { resolve, reject };
    liveWaiters.push(item);
    item.timer = setTimeout(() => {
      const index = liveWaiters.indexOf(item);
      if (index >= 0) {
        liveWaiters.splice(index, 1);
        reject(new Error("Live firmware simulator timed out"));
      }
    }, 5000);
  });
}

async function startLive() {
  stopLive();
  const child = spawn(executable, ["--interactive"], { windowsHide: true, stdio: ["pipe", "pipe", "pipe"] });
  liveChild = child;
  child.stdout.setEncoding("utf8");
  child.stdout.on("data", (chunk) => {
    if (liveChild !== child) return;
    liveBuffer += chunk;
    let newline;
    while ((newline = liveBuffer.indexOf("\n")) >= 0) {
      const line = liveBuffer.slice(0, newline).trim();
      liveBuffer = liveBuffer.slice(newline + 1);
      if (line) acceptLiveLine(line);
    }
  });
  child.on("error", (error) => {
    if (liveChild === child) {
      liveChild = null;
      liveWaiters.splice(0).forEach(({ reject, timer }) => { clearTimeout(timer); reject(error); });
    }
  });
  child.on("exit", () => {
    if (liveChild === child) {
      liveChild = null;
      liveWaiters.splice(0).forEach(({ reject, timer }) => { clearTimeout(timer); reject(new Error("Live simulator stopped")); });
    }
  });
  return waitLiveLine();
}

async function liveStep(url) {
  if (!liveChild) throw new Error("Start live simulator first");
  const number = (name, fallback) => Number(url.searchParams.get(name) ?? fallback);
  const ms = number("ms", 250), load = number("load", 0.5);
  const compressor = number("compressor", 1), enable = number("enable", 1);
  const sensor = number("sensor", 1), driver = number("driver", 1);
  const power = number("power", 1), buttons = number("buttons", 0);
  const access = number("access", 0);
  if (![ms, load, compressor, enable, sensor, driver, power, buttons, access].every(Number.isFinite) ||
      ms < 10 || ms > 5000 || load < 0 || load > 1 || buttons < 0 || buttons > 15 || access < 0 || access > 3) {
    throw new Error("Invalid live controls");
  }
  const result = waitLiveLine();
  liveChild.stdin.write(`STEP ${Math.round(ms)} ${load} ${compressor ? 1 : 0} ${enable ? 1 : 0} ` +
                        `${sensor ? 1 : 0} ${driver ? 1 : 0} ${power ? 1 : 0} ${Math.round(buttons)} ${Math.round(access)}\n`);
  return result;
}

const server = http.createServer((request, response) => {
  const url = new URL(request.url, `http://${host}:${port}`);
  if (request.method !== "GET") {
    reply(response, 405, "text/plain", "Method not allowed");
  } else if (url.pathname === "/") {
    reply(response, 200, "text/html; charset=utf-8", fs.readFileSync(dashboard));
  } else if (url.pathname === "/api/run") {
    runScenario(url, response);
  } else if (url.pathname === "/api/run-all") {
    runAll(response);
  } else if (url.pathname === "/api/live/start") {
    startLive().then((data) => reply(response, 200, "application/json", JSON.stringify(data)))
      .catch((error) => reply(response, 500, "application/json", JSON.stringify({ error: error.message })));
  } else if (url.pathname === "/api/live/step") {
    liveStep(url).then((data) => reply(response, 200, "application/json", JSON.stringify(data)))
      .catch((error) => reply(response, 500, "application/json", JSON.stringify({ error: error.message })));
  } else if (url.pathname === "/history.csv" && liveChild) {
    const result=waitLiveLine();
    liveChild.stdin.write("EXPORT\n");
    result.then(({rows})=>{
      const header=rows.shift();
      rows.sort((a,b)=>parseInt(a,10)-parseInt(b,10));
      response.setHeader("Content-Disposition","attachment; filename=arcton-history.csv");
      reply(response,200,"text/csv",[header,...rows].join("\r\n")+"\r\n");
    }).catch(()=>reply(response,503,"text/plain","Start the simulator and try again"));
  } else if (url.pathname === "/health") {
    reply(response, 200, "application/json", JSON.stringify({ ok: true }));
  } else {
    reply(response, 404, "text/plain", "Not found");
  }
});

function openDashboard() {
  if (process.argv.includes("--no-open")) return;
  const child = spawn("cmd.exe", ["/c", "start", "", `http://${host}:${port}`], {
    detached: true,
    stdio: "ignore",
    windowsHide: true
  });
  child.unref();
}

server.on("error", (error) => {
  if (error.code === "EADDRINUSE") {
    openDashboard();
    process.exit(0);
  }
  console.error(error);
  process.exit(1);
});

server.listen(port, host, () => {
  console.log(`ARCTON simulator: http://${host}:${port}`);
  openDashboard();
});

process.on("exit", stopLive);
process.on("SIGINT", () => { stopLive();process.exit(0); });

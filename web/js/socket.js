"use strict";

const url = (location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws";
const statusLabel = document.querySelector("#status");
const toggle = document.querySelector("#toggle");
const log = document.querySelector("#log");
const input = document.querySelector("#message");
const send = document.querySelector("#send");
const pending = new Map();
let socket;
let sequence = 0;
document.querySelector("#url").textContent = url;

function record(kind, source, message) {
  const row = document.createElement("li");
  row.className = kind;
  const time = document.createElement("time");
  time.textContent = new Date().toLocaleTimeString("vi-VN", { hour12: false });
  const label = document.createElement("strong");
  label.textContent = source;
  const text = document.createElement("span");
  text.textContent = message;
  row.append(time, label, text);
  log.append(row);
  if (log.children.length > 100) log.firstElementChild.remove();
  log.scrollTop = log.scrollHeight;
}

function setState(state, title, action) {
  statusLabel.className = state;
  statusLabel.textContent = title;
  toggle.textContent = action;
  toggle.disabled = state === "waiting";
  input.disabled = state !== "online";
  send.disabled = input.disabled;
}

function connect() {
  setState("waiting", "Đang kết nối", "Đang kết nối");
  socket = new WebSocket(url);
  socket.onopen = () => {
    record("system", "Hệ thống", "Đã mở kết nối WebSocket.");
  };
  socket.onmessage = event => {
    const { type, data, id } = JSON.parse(event.data);
    if (type === "hello") {
      setState("online", "Đã kết nối", "Ngắt kết nối");
      record("received", "Server", "Đã nhận hello · Giới hạn " + data.maxMessageBytes / 1024 + " KiB.");
    } else if (type === "echo") {
      const elapsed = performance.now() - pending.get(id);
      record("received", "Server", data.text + "  ·  " + elapsed.toFixed(1) + " ms");
    } else if (type === "error") {
      record("error", "Lỗi", data.code);
    }
    pending.delete(id);
  };
  socket.onclose = event => {
    pending.clear();
    setState("offline", "Đã ngắt kết nối", "Kết nối lại");
    record(event.wasClean ? "system" : "error", "Hệ thống", "Kết nối đã đóng · Mã " + event.code);
  };
}

toggle.onclick = () => {
  if (socket.readyState === WebSocket.CLOSED) {
    connect();
  } else {
    setState("waiting", "Đang ngắt", "Đang ngắt");
    socket.close(1000);
  }
};
document.querySelector("#clear").onclick = () => log.replaceChildren();
document.querySelector("form").onsubmit = event => {
  event.preventDefault();
  if (!input.value.trim() || socket.readyState !== WebSocket.OPEN) {
    input.focus();
    return;
  }
  const id = String(++sequence);
  const text = input.value;
  pending.set(id, performance.now());
  socket.send(JSON.stringify({ v: 1, id, type: "echo", data: { text } }));
  record("sent", "Bạn", text);
  input.value = "";
  input.focus();
};
connect();

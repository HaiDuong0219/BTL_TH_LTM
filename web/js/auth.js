"use strict";

const find = selector => document.querySelector(selector);
const form = find("#account");
const username = find("#username");
const password = find("#password");
const confirmation = find("#confirm");
const feedback = find("#feedback");
const messages = {
  INVALID_USERNAME: "Tên tài khoản cần 3–24 ký tự gồm chữ cái A–Z, a–z, số hoặc dấu gạch dưới.",
  INVALID_PASSWORD: "Mật khẩu cần từ 8 đến 128 ký tự.",
  USERNAME_TAKEN: "Tên tài khoản này đã được sử dụng.",
  INVALID_CREDENTIALS: "Tên tài khoản hoặc mật khẩu không đúng.",
  RATE_LIMITED: "Bạn đã thử nhiều lần. Vui lòng đợi một phút rồi thử lại.",
  SERVER_BUSY: "Máy chủ đang bận. Vui lòng thử lại sau.",
  STORAGE_ERROR: "Máy chủ chưa thể xử lý tài khoản. Vui lòng thử lại."
};
let registering = false;
let connected = false;
let pending = null;
let sequence = 0;
let socket;
// Chỉ giữ vé trong tab hiện tại. Không lưu mật khẩu hoặc phát lại lệnh của ván.
let resume = null;
let ticketRequest = null;
let retryTimer;
let attempts = 0;
const retryDelays = [1, 2, 4, 8, 8, 8, 8, 8];

function notify(text, success = false) {
  feedback.classList.toggle("success", success);
  feedback.textContent = text;
}

function controls() {
  find("#submit").disabled = find("#logout").disabled = !connected || !!pending;
  find("#mode").disabled = !!pending;
  username.readOnly = password.readOnly = confirmation.readOnly = !!pending;
  find("#submit span").textContent = pending ? "Đang xử lý…" : registering ? "Đăng ký" : "Đăng nhập";
}

function reveal(show) {
  password.type = show ? "text" : "password";
  find("#reveal").setAttribute("aria-pressed", String(show));
  find("#reveal").setAttribute("aria-label", show ? "Ẩn mật khẩu" : "Hiện mật khẩu");
}

function setMode(register) {
  registering = register;
  password.value = confirmation.value = "";
  reveal(false);
  find("#again").hidden = find("#name-help").hidden = !register;
  confirmation.required = register;
  password.autocomplete = register ? "new-password" : "current-password";
  password.placeholder = register ? "Từ 8 đến 128 ký tự" : "Nhập mật khẩu";
  find("h1").textContent = register ? "Đăng ký" : "Đăng nhập";
  document.title = find("h1").textContent + " · Ma Sói";
  find("#intro").textContent = register ? "Tạo tài khoản để gia nhập ngôi làng." : "Chào mừng bạn trở lại ngôi làng!";
  find(".switch span").textContent = register ? "Đã có tài khoản?" : "Chưa có tài khoản?";
  find("#mode").textContent = register ? "Đăng nhập" : "Đăng ký";
  notify("");
  controls();
}

function profile(user) {
  find("#login-screen").hidden = !!user;
  find("#profile").hidden = !user;
  find("#player").textContent = user ? user.username : "";
  find("#uid").textContent = user ? "#" + user.userId : "";
  document.title = user ? "Sảnh làng · Ma Sói" : find("h1").textContent + " · Ma Sói";
  roomUI.session(user, socket);
}

function request(type, data) {
  if (!connected || pending || socket.readyState !== WebSocket.OPEN) return;
  if (type === "auth.logout") resume = ticketRequest = null;
  const id = String(++sequence);
  pending = { id, type };
  socket.send(JSON.stringify({ v: 1, id, type, data }));
  password.value = confirmation.value = "";
  reveal(false);
  notify("");
  controls();
}

function trackGame(type, data, id) {
  if (ticketRequest && id === ticketRequest.id) {
    if (type === "ok") resume = { gameId: ticketRequest.gameId, ticket: data.ticket };
    ticketRequest = null;
    return true;
  }
  if (type === "room.state" || type === "room.closed" || type === "game.result")
    resume = ticketRequest = null;
  if (type === "game.state" && resume?.gameId !== data.gameId &&
      ticketRequest?.gameId !== data.gameId && pending?.type !== "auth.logout") {
    const id = String(++sequence);
    ticketRequest = { id, gameId: data.gameId };
    socket.send(JSON.stringify({ v: 1, id, type: "auth.ticket", data: { gameId: data.gameId } }));
  }
  return false;
}

function onMessage(event) {
  const { type, data, id } = JSON.parse(event.data);
  if (type === "hello") {
    connected = true;
    find("#status").textContent = "Đã kết nối";
    find("#status").className = "online";
    if (resume) {
      request("auth.resume", resume);
      notify("Đang khôi phục ván chơi…");
    } else {
      attempts = 0;
    }
    controls();
    return;
  }
  if (trackGame(type, data, id)) return;
  if (!pending || pending.id !== id) {
    roomUI.receive(type, data, id);
    return;
  }
  const action = pending.type;
  pending = null;
  if (action === "auth.resume") {
    if (type === "error" && data.code === "SESSION_ACTIVE" && attempts < retryDelays.length) {
      socket.close();
      return;
    }
    resume = null;
    attempts = 0;
    if (type === "ok") profile(data);
    else notify("Không thể khôi phục tự động. Hãy đăng nhập lại để vào ván nếu ván vẫn còn.");
    controls();
    return;
  }
  if (type === "error") {
    notify(messages[data.code] || "Yêu cầu không hợp lệ. Vui lòng thử lại.");
  } else if (type === "ok") {
    if (action === "auth.register") {
      setMode(false);
      notify("Đăng ký thành công. Nhập mật khẩu để đăng nhập.", true);
      password.focus();
    } else if (action === "auth.login") {
      profile(data);
    } else if (action === "auth.logout") {
      profile(null);
      setMode(false);
      notify("Bạn đã đăng xuất.", true);
    }
  }
  controls();
}

function connect() {
  clearTimeout(retryTimer);
  find("#retry").hidden = true;
  find("#status").textContent = "Đang kết nối";
  find("#status").className = "";
  notify("");
  socket = new WebSocket((location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws");
  socket.onmessage = onMessage;
  socket.onclose = event => {
    connected = false;
    pending = ticketRequest = null;
    profile(null);
    setMode(false);
    find("#status").textContent = "Đã ngắt kết nối";
    find("#status").className = "offline";
    find("#retry").hidden = false;
    if (event.code === 4001) {
      resume = null;
      notify("Tài khoản đã đăng nhập ở nơi khác.");
      return;
    }
    if (attempts < retryDelays.length) {
      const delay = retryDelays[attempts++];
      notify("Mất kết nối. Thử lại sau " + delay + " giây (" + attempts + "/" + retryDelays.length + ").");
      retryTimer = setTimeout(connect, delay * 1000);
    } else {
      notify("Chưa kết nối được. Kiểm tra mạng và bấm Kết nối lại.");
    }
  };
}

find("#retry").onclick = () => {
  attempts = 0;
  connect();
};
find("#mode").onclick = () => setMode(!registering);
find("#reveal").onclick = () => reveal(password.type === "password");
find("#logout").onclick = () => roomUI.logout(() => request("auth.logout", {}));
form.onsubmit = event => {
  event.preventDefault();
  if (!/^[A-Za-z0-9_]{3,24}$/.test(username.value))
    return notify(messages.INVALID_USERNAME);
  const count = Array.from(password.value).length;
  if (count < 8 || count > 128)
    return notify(messages.INVALID_PASSWORD);
  if (registering && password.value !== confirmation.value)
    return notify("Mật khẩu xác nhận chưa khớp.");
  request(registering ? "auth.register" : "auth.login", {
    username: username.value, password: password.value
  });
};
connect();

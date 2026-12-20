"use strict";

const roomUI = (() => {
  const $ = selector => document.querySelector(selector);
  const requests = new Map();
  const invites = new Map();
  const { avatar } = portraits;
  const errors = {
    INVALID_SETTINGS: "Thời lượng không hợp lệ. Hãy kiểm tra luật phòng.",
    NOT_ENOUGH_PLAYERS: "Cần ít nhất 5 người chơi, chưa tính quản trò.",
    GAME_IN_PROGRESS: "Phòng đã bắt đầu ván. Danh sách ghế đang khóa.",
    CHAT_CLOSED: "Bạn không thể gửi tin trong pha này.",
    STALE_PHASE: "Đã qua lượt. Hãy kiểm tra pha hiện tại.",
    NO_GAME: "Ván đã dừng.",
    GAME_OVER: "Ván đã có kết quả. Hãy chờ trở về phòng.",
    AUTH_PENDING: "Vui lòng chờ lưu avatar.",
    STORAGE_ERROR: "Chưa lưu được avatar. Hãy thử lại.",
    SERVER_BUSY: "Máy chủ đang bận. Hãy thử lại.",
    ROOM_NOT_FOUND: "Phòng không tồn tại hoặc đã đóng.",
    ROOM_FULL: "Phòng đã đủ 10 người chơi.",
    ALREADY_IN_ROOM: "Bạn đã ở trong một phòng.",
    NOT_IN_ROOM: "Bạn chưa tham gia phòng.",
    FORBIDDEN: "Bạn không có quyền thực hiện thao tác này.",
    INVALID_TARGET: "Không thể chọn người này trong lượt hiện tại.",
    PLAYER_OFFLINE: "Không tìm thấy người chơi đang trực tuyến với tên này.",
    PLAYER_BUSY: "Người chơi đã ở trong một phòng.",
    INVALID_MESSAGE: "Tin nhắn cần từ 1 đến 300 ký tự và không chứa ký tự điều khiển.",
    CHAT_RATE_LIMITED: "Bạn gửi quá nhanh. Hãy đợi vài giây trước khi gửi tiếp."
  };
  let user, socket, room, timer;
  let sequence = 0;

  function element(tag, text, className) {
    const item = document.createElement(tag);
    if (text !== undefined) item.textContent = text;
    if (className) item.className = className;
    return item;
  }

  function button(label, action, style = "outline") {
    const item = element("button", label, style);
    item.onclick = action;
    return item;
  }

  function notice(text, error = false) {
    clearTimeout(timer);
    $("#notice").textContent = text;
    $("#notice").className = error ? "warning" : "";
    timer = setTimeout(() => { $("#notice").textContent = ""; }, 5000);
  }

  function ask(question, action) {
    const dialog = $("#confirm-action");
    $("#question").textContent = question;
    dialog.returnValue = "cancel";
    dialog.onclose = () => {
      if (dialog.returnValue === "accept") action();
    };
    dialog.showModal();
  }

  function send(type, data = {}) {
    if (!user || socket.readyState !== WebSocket.OPEN) return;
    const id = "r" + (++sequence);
    requests.set(id, { type, data });
    socket.send(JSON.stringify({ v: 1, id, type, data }));
  }

  function exitRoom() {
    $("#rules").close();
    room = null;
    $("#avatar").disabled = false;
    $("#avatar").title = "Đổi avatar";
    $("#avatar").setAttribute("aria-label", "Đổi avatar");
    $("#closet").close();
    $(".host-emblem").replaceChildren();
    gameUI.reset();
    $("#confirm-action").close("cancel");
    $("#waiting").hidden = true;
    $("#lobby").hidden = false;
    $("#messages").replaceChildren();
    $("#seats").replaceChildren();
    $("#rooms").replaceChildren();
    $("#invites").replaceChildren();
    invites.clear();
    for (const selector of ["#code", "#target", "#text"]) $(selector).value = "";
    if (user) {
      document.title = "Sảnh làng · Ma Sói";
      if (!user.inGame) send("room.list");
    }
  }

  function session(account, connection) {
    user = account;
    socket = connection;
    requests.clear();
    notice("");
    $(".user-bar").hidden = !user;
    $("#avatar").replaceChildren(...(user ? [avatar(user.userId, user.avatar)] : []));
    $("#save-look").disabled = false;
    exitRoom();
  }

  let selected;
  function drawGallery() {
    const gallery = $("#gallery");
    gallery.replaceChildren();
    portraits.names.forEach((name, i) => {
      const pick = button(name, () => {
        selected = i + 1;
        for (const item of gallery.children)
          item.setAttribute("aria-pressed", String(item === pick));
      }, "look");
      pick.prepend(avatar(i + 1));
      pick.setAttribute("aria-pressed", String(selected === i + 1));
      gallery.append(pick);
    });
  }

  $("#avatar").onclick = () => {
    if (!user || room) return;
    selected = user.avatar || (user.userId - 1) % portraits.names.length + 1;
    drawGallery();
    $("#closet").showModal();
  };
  $("#discard").onclick = () => $("#closet").close();
  $("#save-look").onclick = () => {
    $("#save-look").disabled = true;
    send("profile.avatar", { avatar: selected });
  };
  $("#guide-open").onclick = () => $("#guide").showModal();
  $("#guide button").onclick = () => $("#guide").close();
  for (const item of document.querySelectorAll("[data-sign]"))
    item.prepend(portraits.badge(item.dataset.sign));
  $("#friends").append(avatar(4), avatar(1), avatar(2));
  $("#to-chat").onclick = () => $(".chat").scrollIntoView({ block: "start" });
  $("#to-board").onclick = () => $(".seating").scrollIntoView({ block: "start" });

  function join(code) {
    send("room.join", { code });
  }

  function renderInvites() {
    const list = $("#invites");
    list.replaceChildren();
    for (const [code, host] of invites) {
      const row = element("div", undefined, "invitation");
      row.append(element("b", host + " mời bạn vào phòng " + code),
                 button("Từ chối", () => { invites.delete(code); renderInvites(); }),
                 button("Chấp nhận", () => join(code), "solid"));
      list.append(row);
    }
  }

  function renderLobby(rooms) {
    const list = $("#rooms");
    list.replaceChildren();
    $("#total").textContent = rooms.length;
    if (!rooms.length) {
      const empty = element("div", undefined, "empty");
      empty.append(portraits.badge("VILLAGER"), element("b", "Chưa có phòng đang mở"),
        element("span", "Tạo phòng để mời bạn bè vào làng."));
      list.append(empty);
    }
    for (const entry of rooms) {
      const row = element("div", undefined, "room-row");
      const host = element("span", "Quản trò · " + entry.hostName);
      const count = element("span", entry.count + "/" + entry.capacity, "occupancy");
      const full = entry.count >= entry.capacity;
      const enter = button(full ? "Đã đầy" : "Tham gia", () => join(entry.code), "solid");
      enter.disabled = full;
      row.append(portraits.badge("VILLAGER"), element("b", entry.code), host, count, enter);
      list.append(row);
    }
    for (const code of invites.keys()) {
      if (!rooms.some(entry => entry.code === code)) invites.delete(code);
    }
    renderInvites();
  }

  function system(text) {
    const log = $("#messages");
    log.append(element("div", text, "line-info"));
    scrollChat();
  }

  function scrollChat() {
    const log = $("#messages");
    while (log.childElementCount > 100) log.firstElementChild.remove();
    log.scrollTop = log.scrollHeight;
  }

  function renderChat(data) {
    const mine = data.senderId === user.userId;
    const row = element("div", undefined, mine ? "bubble mine" : "bubble");
    if (data.channel === "WOLVES") row.classList.add("wolf-message");
    if (data.channel === "DEAD") row.classList.add("dead-message");
    const sender = data.username + (data.channel === "WOLVES" ? " · Sói" :
      data.channel === "DEAD" ? " · Người chết" :
      data.senderId === room.hostId ? " · Quản trò" : "");
    const author = room.players.find(p => p.id === data.senderId);
    const line = element("div", undefined, "speech");
    line.append(element("small", sender), element("div", data.text));
    row.append(avatar(data.senderId, author ? author.avatar : room.hostAvatar), line);
    $("#messages").append(row);
    scrollChat();
  }

  const times = {
    night: [5, 15, 30, 45, 60], witch: [2, 10, 12, 15, 20],
    discuss: [6, 30, 60, 90, 120], vote: [3, 15, 30, 45, 60]
  };

  function fillRules() {
    const s = room.settings;
    const editable = !room.gameId && room.hostId === user.userId;
    $("#rules-title").textContent = editable ? "Cài đặt phòng" : "Luật phòng";
    $("#rules-help").textContent = room.gameId ? "Luật đã khóa cho đến khi ván kết thúc." :
      editable ? "Áp dụng cho cả phòng khi bạn lưu." : "Chỉ quản trò được thay đổi trước khi bắt đầu.";
    $("#reveal-death").checked = s.revealOnDeath;
    $("#reveal-death").disabled = !editable;
    $("#dead-chat").checked = s.deadChat;
    $("#allow-skip").checked = s.allowSkip;
    $("#dead-chat").disabled = $("#allow-skip").disabled = !editable;
    for (const [key, seconds] of Object.entries(times)) {
      const select = $("#time-" + key);
      const values = s.fast ? seconds : seconds.slice(1);
      select.replaceChildren(...values.map(n => new Option(n + " giây", n)));
      select.value = s[key];
      select.disabled = !editable;
    }
    $("#save-rules").hidden = !editable;
    $("#save-rules").disabled = false;
  }

  $("#open-rules").onclick = () => {
    fillRules();
    $("#rules").showModal();
  };
  $("#close-rules").onclick = () => $("#rules").close();
  $("#save-rules").onclick = () => {
    const settings = { revealOnDeath: $("#reveal-death").checked, deadChat: $("#dead-chat").checked,
      allowSkip: $("#allow-skip").checked };
    for (const key of Object.keys(times))
      settings[key] = Number($("#time-" + key).value);
    $("#save-rules").disabled = true;
    send("room.settings", settings);
  };

  function renderRoom(state) {
    const playing = !!state.gameId;
    if (playing !== !!room?.gameId) {
      $("#rules").close();
      $("#confirm-action").close("cancel");
      $("#text").value = "";
      $("#messages").replaceChildren();
      notice("");
    }
    user.inGame = playing;
    if (!room) {
      $("#messages").replaceChildren();
      system("Bạn đã vào phòng " + state.code + ".");
      notice("");
    } else {
      for (const p of state.players)
        if (!room.players.some(old => old.id === p.id)) system(p.name + " đã vào phòng.");
      for (const p of room.players)
        if (!state.players.some(next => next.id === p.id)) system(p.name + " đã rời phòng.");
    }
    if (playing) {
      if (room?.gameId !== state.gameId || room.phaseId !== state.phaseId)
        system(gameUI.phaseTitle(state));
      if (state.deaths && (!room?.deaths || room.round !== state.round))
        system(gameUI.report(state));
      if (state.voteResult && (!room?.voteResult || room.round !== state.round))
        system(gameUI.voteReport(state));
    } else {
      if (room?.gameId) system(room.phase === "FINISHED" ?
        "Ván đã kết thúc. Quản trò có thể bắt đầu ván mới." : "Quản trò đã hủy ván.");
      gameUI.reset();
    }
    room = state;
    const host = room.hostId === user.userId;
    const s = room.settings;
    $("#open-rules").textContent = host && !playing ? "Cài đặt phòng" : "Luật phòng";
    $("#room-rules").hidden = playing;
    $("#room-rules").textContent = (s.revealOnDeath ? "Lộ vai khi chết" : "Ẩn vai khi chết") +
      " · Đêm " + s.night + "s · Phù Thủy " + s.witch + "s · Thảo luận " + s.discuss + "s · Bầu " + s.vote + "s";
    if ($("#rules").open && !host) fillRules();
    document.title = "Phòng " + room.code + " · Ma Sói";
    $("#lobby").hidden = true;
    $("#waiting").hidden = false;
    $("#closet").close();
    $("#avatar").disabled = true;
    $("#avatar").title = "Đổi avatar tại sảnh";
    $("#avatar").setAttribute("aria-label", "Avatar của bạn");
    $(".host-emblem").replaceChildren(avatar(room.hostId, room.hostAvatar));
    $("#room-code").textContent = room.code;
    $("#host").textContent = room.hostName + (host ? " (bạn)" : "") +
      (room.hostOnline === false ? " · Mất kết nối" : "");
    $("#count").textContent = room.players.length + "/" + room.capacity;
    $("#alive").textContent = playing ? room.players.filter(p => p.alive).length + " còn sống" : "";
    $("#leave").textContent = host ? "Giải tán phòng" : "Rời phòng";
    $("#leave").hidden = $("#copy").hidden = playing;
    $("#stop").hidden = !host || !playing || ["DAWN", "RESOLVE", "FINISHED"].includes(state.phase);
    if (state.phase === "FINISHED") $("#confirm-action").close("cancel");
    $("#start").hidden = !host || playing;
    $("#start").disabled = room.players.length < 5;
    $("#invite").hidden = !host || playing;
    $("#minimum").hidden = playing;
    $("#invite button").disabled = room.players.length >= room.capacity;
    const missing = 5 - room.players.length;
    $("#minimum").textContent = missing > 0 ? "Cần thêm " + missing + " người chơi để đủ 5 ghế." :
      "Đã đủ số người chơi tối thiểu.";
    const seats = $("#seats");
    seats.replaceChildren();
    for (let n = 1; n <= room.capacity; n++) {
      const p = room.players.find(player => player.seat === n);
      const tile = element("div", undefined, "seat" + (p ? " occupied" : ""));
      tile.append(element("span", String(n).padStart(2, "0"), "seat-number"));
      if (p) {
        tile.append(avatar(p.id, p.avatar), element("b", p.name));
        if (p.id === user.userId) tile.classList.add("mine");
        if (p.id === user.userId) tile.append(element("small", "Bạn"));
        if (p.alive === false) {
          tile.classList.add("dead");
          tile.append(element("small", state.voteResult?.eliminatedId === p.id ? "Bị loại" : "Đã chết"));
        }
        if (!p.online) {
          tile.classList.add("offline");
          tile.append(element("small", "Mất mạng"));
        }
        if (host && !playing) {
          const kick = button("Loại", () => ask("Loại " + p.name + " khỏi phòng?",
            () => send("room.kick", { targetId: p.id })), "kick");
          kick.setAttribute("aria-label", "Loại " + p.name);
          tile.append(kick);
        }
      } else {
        tile.append(element("span", "Trống", "vacant"));
      }
      seats.append(tile);
    }
    if (playing) gameUI.render(state, send);
  }

  function receive(type, data, id) {
    if (!user) return;
    if (id) {
      const request = requests.get(id);
      if (!request) return;
      requests.delete(id);
      if (request.type === "room.settings") {
        $("#rules").close();
        if (type === "ok") notice("Đã lưu luật phòng.");
      }
      if (request.type === "profile.avatar") {
        $("#save-look").disabled = false;
        $("#closet").close();
        if (type === "ok") {
          user.avatar = data.avatar;
          $("#avatar").replaceChildren(avatar(user.userId, user.avatar));
          notice("Đã lưu avatar.");
        }
      }
      if (type === "error") {
        notice(errors[data.code] || "Không thể thực hiện yêu cầu.", true);
        if (request.type === "chat.send" && room && !room.gameId && !request.data.gameId && !$("#text").value)
          $("#text").value = request.data.text;
        return;
      }
      if (request.type === "room.list") renderLobby(data.rooms);
      if (request.type === "room.leave") exitRoom();
      if (request.type === "room.invite") {
        notice("Đã mời " + request.data.username + ".");
        $("#target").value = "";
      }
      return;
    }
    if (type === "game.votes") gameUI.receiveVotes(data);
    if (type === "game.skips") interactions.receiveSkip(data);
    if (type === "room.state" || type === "game.state" || type === "game.result") renderRoom(data);
    if (type === "lobby.state" && !room) renderLobby(data.rooms);
    if (type === "room.invited" && !room) {
      invites.set(data.code, data.hostName);
      renderInvites();
    }
    if (room && data.code === room.code) {
      if (type === "chat.message") renderChat(data);
      if (type === "room.removed" || type === "room.closed") {
        user.inGame = false;
        exitRoom();
        notice(type === "room.removed" ? "Quản trò đã loại bạn khỏi phòng." : "Phòng đã đóng.", true);
      }
    }
  }

  $("#create").onclick = () => send("room.create");
  $("#start").onclick = () => send("game.start");
  $("#stop").onclick = () => ask("Hủy ván và quay về phòng chờ? Ván này sẽ không có kết quả.", () => send("game.stop"));
  document.addEventListener("visibilitychange", () => {
    if (!document.hidden && room?.gameId) send("state.get");
  });
  $("#join").onsubmit = event => {
    event.preventDefault();
    join($("#code").value.trim().toUpperCase());
  };
  $("#invite").onsubmit = event => {
    event.preventDefault();
    send("room.invite", { username: $("#target").value.trim() });
  };
  $("#leave").onclick = () => {
    if (room.hostId === user.userId)
      ask("Giải tán phòng và đưa mọi người về sảnh?", () => send("room.leave"));
    else send("room.leave");
  };
  $("#copy").onclick = async () => {
    const code = room.code;
    try {
      await navigator.clipboard.writeText(code);
      notice("Đã sao chép mã " + code + ".");
    } catch {
      notice("Mã phòng của bạn là " + code + ".");
    }
  };
  $("#chat").onsubmit = event => {
    event.preventDefault();
    if ($("#text").disabled) return;
    const text = $("#text").value.trim();
    if (!text || Array.from(text).length > 300) return notice(errors.INVALID_MESSAGE, true);
    const data = room.gameId ? { text, gameId: room.gameId, phaseId: room.phaseId } : { text };
    send(interactions.inDeadChat() ? "chat.dead" : "chat.send", data);
    $("#text").value = "";
    $("#text").focus();
  };

  function logout(action) {
    if (room?.gameId)
      ask("Đăng xuất khỏi ván? Đăng nhập lại để trở về đúng vị trí.", action);
    else if (room && room.hostId === user.userId)
      ask("Đăng xuất sẽ giải tán phòng. Tiếp tục?", action);
    else action();
  }
  return { receive, session, logout };
})();

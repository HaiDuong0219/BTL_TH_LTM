"use strict";

const gameUI = (() => {
  const $ = selector => document.querySelector(selector);
  const roles = {
    WEREWOLF: "Ma Sói", VILLAGER: "Dân Làng", SEER: "Tiên Tri",
    WITCH: "Phù Thủy", GUARD: "Bảo Vệ"
  };
  const phases = {
    NIGHT: "Ban đêm", WITCH: "Lượt Phù Thủy", DAWN: "Bình minh",
    DISCUSS: "Thảo luận", VOTE: "Bỏ phiếu", RESOLVE: "Tổng kết ngày", FINISHED: "Kết thúc ván"
  };
  let current = null;
  let deadline = 0;
  let interval = null;
  let hidden = false;
  let hiddenGameId = null;
  let sendCommand;
  const verbs = { WOLF_PICK: "Cắn", GUARD: "Bảo vệ", SEER_CHECK: "Soi", HEAL: "Cứu", POISON: "Đầu độc", VOTE: "Bỏ phiếu" };
  const winners = { VILLAGE: "Phe Dân Làng thắng", WOLVES: "Phe Ma Sói thắng", DRAW: "Hai phe hòa" };

  function publicName(p) {
    return p.role ? p.name + " (" + roles[p.role] + ")" : p.name;
  }

  function voteReport(state) {
    const result = state.voteResult;
    if (result.status === "NO_VOTES") return "Không có phiếu. Không ai bị loại.";
    if (result.status === "TIE") return "Hòa phiếu cao nhất. Không ai bị loại.";
    if (result.status === "INSUFFICIENT")
      return "Không đủ " + result.required + " phiếu. Không ai bị treo cổ.";
    return publicName(state.players.find(p => p.id === result.eliminatedId)) + " bị treo cổ.";
  }

  function showResults(state) {
    const finished = state.phase === "FINISHED";
    $("#outcome").hidden = !finished;
    $("#vote-result").hidden = !state.voteResult;
    $("#vote-result").textContent = state.voteResult ? voteReport(state) : "";
    if (finished) {
      const living = state.players.filter(p => p.alive);
      const wolves = living.filter(p => p.role === "WEREWOLF").length;
      $("#outcome").dataset.winner = state.winner;
      $("#winner").textContent = winners[state.winner];
      $("#reason").textContent = "Còn sống · " + wolves + " Sói · " + (living.length - wolves) +
        " phe Làng. " + (state.hostOnline ? "Tự về phòng chờ khi hết giờ." : "Phòng sẽ đóng nếu quản trò chưa trở lại.");
    }
    for (const p of state.players) {
      const tile = $("#seats").children[p.seat - 1];
      const count = state.voteResult?.counts.find(c => c.id === p.id);
      if (count) {
        const tag = document.createElement("span");
        tag.className = "votes";
        tag.textContent = count.votes + " phiếu";
        tile.append(tag);
      }
      if (p.role) {
        const badge = document.createElement("span");
        badge.className = "revealed " + (p.role === "WEREWOLF" ? "wolf" : "village");
        badge.append(portraits.badge(p.role), roles[p.role]);
        tile.append(badge);
      }
    }
  }

  function report(state) {
    const names = state.players.filter(p => state.deaths.includes(p.id)).map(publicName);
    return names.length ? "Đã chết trong đêm · " + names.join(", ") : "Đêm qua không có ai chết.";
  }

  function seatName(seat) {
    return "#" + seat + " " + current.players.find(p => p.seat === seat).name;
  }

  function showHistory() {
    const history = current.voteHistory || [];
    const panel = $("#history");
    panel.hidden = !history.length;
    const list = panel.querySelector("div");
    list.replaceChildren();
    const labels = { NO_VOTES: "Không có phiếu", TIE: "Hòa", INSUFFICIENT: "Thiếu phiếu" };
    for (const day of history.slice().reverse()) {
      const group = document.createElement("details");
      const summary = document.createElement("summary");
      const outcome = day.eliminatedSeat ? "Loại " + seatName(day.eliminatedSeat) : labels[day.status];
      summary.textContent = "Ngày " + day.round + " · " + outcome + " · Ngưỡng " + day.required;
      group.append(summary);
      day.targets.forEach((target, i) => {
        if (target < 0) return;
        const line = document.createElement("div");
        line.textContent = seatName(i + 1) + " → " + (target ? seatName(target) : "Bỏ qua");
        group.append(line);
      });
      list.append(group);
    }
  }

  function showBallot() {
    const ballot = current.ballot;
    $("#ballot").hidden = !ballot;
    if (!ballot) return;
    const { targets, required } = ballot;
    const living = current.players.filter(p => p.alive);
    const voters = Array.from({ length: current.capacity + 1 }, () => []);
    targets.forEach((target, i) => {
      if (target > 0) voters[target].push(i + 1);
    });
    const high = Math.max(...voters.map(group => group.length));
    const leaders = living.filter(p => high && voters[p.seat].length === high);
    const tied = leaders.length > 1;
    const danger = !tied && high >= required;
    $("#threshold").textContent = "Cần " + required + " phiếu để treo cổ";
    $("#participation").textContent = targets.filter(n => n > 0).length + "/" + living.length + " đã bầu";
    $("#ballot").dataset.danger = danger;
    $("#vote-alert").textContent = !high ? "Số dưới avatar là ghế của người bỏ phiếu." :
      tied ? "Hòa ở " + high + " phiếu · Chưa ai bị loại" :
      seatName(leaders[0].seat) + (danger ? " có nguy cơ bị treo cổ khi hết giờ." :
        " dẫn đầu · Còn thiếu " + (required - high) + " phiếu.");
    for (const p of living) {
      const tile = $("#seats").children[p.seat - 1];
      const seats = voters[p.seat];
      const leading = leaders.includes(p);
      tile.classList.toggle("leading", leading && !tied && !danger);
      tile.classList.toggle("tied", leading && tied);
      tile.classList.toggle("danger", leading && danger);
      let box = tile.querySelector(".tally");
      if (!box) {
        box = document.createElement("div");
        box.className = "tally";
        tile.append(box);
      }
      const count = document.createElement("strong");
      count.textContent = seats.length + "/" + required + " phiếu";
      const bar = document.createElement("span");
      bar.style.setProperty("--fill", Math.min(100, 100 * seats.length / required) + "%");
      const chips = document.createElement("div");
      for (const n of seats) {
        const chip = document.createElement("span");
        chip.textContent = n;
        chip.title = seatName(n);
        chip.setAttribute("aria-label", seatName(n));
        chips.append(chip);
      }
      box.replaceChildren(count, bar, chips);
    }
  }

  function receiveVotes(data) {
    if (current?.phase !== "VOTE" || current.gameId !== data.gameId || current.phaseId !== data.phaseId) return;
    current.ballot = data.ballot;
    const me = current.players.find(p => p.id === current.self.id);
    if (me?.alive) {
      const target = current.players.find(p => p.seat === data.ballot.targets[me.seat - 1]);
      if (current.self.choice?.targetId !== target?.id) {
        current.self.choice = target ? { action: "VOTE", targetId: target.id } : null;
        showActions(current.self);
      }
    }
    showBallot();
    tick();
  }

  function playerName(id) {
    return current.players.find(p => p.id === id)?.name;
  }

  function choose(action, targetId) {
    if (!current || performance.now() >= deadline) return;
    const { gameId, phaseId } = current;
    if (current.phase === "VOTE")
      sendCommand("game.vote", { gameId, phaseId, targetId });
    else if (!hidden)
      sendCommand("game.action", { gameId, phaseId, action, targetId });
  }

  function instruction(self) {
    if (self.role === "WITCH" && current.phase === "WITCH") {
      const heal = self.victimId ? "Có thể cứu " + playerName(self.victimId) + ". " :
        self.healLeft ? "Không có ai cần cứu. " : "";
      return heal + (self.poisonLeft ? "Chọn một ghế để dùng độc. Mỗi đêm chỉ dùng một bình." : "");
    }
    if (self.actions.includes("WOLF_PICK")) return "Chọn con mồi cùng bầy. Nếu hòa, máy chủ chọn ngẫu nhiên một mục tiêu dẫn đầu.";
    if (self.actions.includes("SEER_CHECK")) return "Chọn một người để soi. Kết quả hiện khi hết pha Ban đêm.";
    if (self.actions.includes("GUARD")) return self.lastGuardId ?
      "Chọn người bảo vệ. Đêm trước bạn đã chọn " + playerName(self.lastGuardId) + "." :
      "Chọn một người để bảo vệ. Bạn có thể tự bảo vệ.";
    if (self.role === "WITCH" && current.phase === "NIGHT") return "Chờ lượt Phù Thủy.";
    return "";
  }

  function showActions(self) {
    const { choice, victimId, actions } = self;
    const voting = actions.includes("VOTE");
    const conceal = hidden && !voting;
    $("#choice-controls").hidden = conceal || (!choice && !victimId);
    $("#heal").hidden = !victimId;
    const healing = !hidden && choice?.action === "HEAL";
    $("#heal").textContent = victimId && !hidden ? (healing ? "✓ Cứu " : "Cứu ") + playerName(victimId) : "";
    $("#heal").setAttribute("aria-pressed", String(healing));
    $("#heal").onclick = () => choose("HEAL", victimId);
    $("#cancel-pick").hidden = !choice;
    $("#cancel-pick").textContent = voting ? "Rút phiếu" : "Hủy chọn";
    $("#choice").textContent = choice && !conceal ?
      (voting ? "Đã bỏ phiếu cho " : "Đã chọn · " + verbs[choice.action] + " ") + playerName(choice.targetId) : "";
    const action = actions.find(a => a !== "HEAL");
    for (const p of current.players) {
      const tile = $("#seats").children[p.seat - 1];
      tile.querySelector(".pick")?.remove();
      tile.classList.toggle("picked", !conceal && !healing && choice?.targetId === p.id);
      if (conceal || !action || !p.alive) continue;
      if (action !== "GUARD" && p.id === self.id) continue;
      if (action === "GUARD" && p.id === self.lastGuardId) continue;
      if (action === "WOLF_PICK" && self.wolfIds.includes(p.id)) continue;
      const button = document.createElement("button");
      button.className = "pick";
      button.setAttribute("aria-label", verbs[action] + " " + p.name);
      button.setAttribute("aria-pressed", String(choice?.action === action && choice.targetId === p.id));
      button.onclick = () => choose(action, p.id);
      const label = document.createElement("span");
      label.textContent = verbs[action];
      button.append(label);
      tile.append(button);
    }
  }

  function showChecks(checks) {
    const log = $("#checks");
    log.hidden = hidden || !checks?.length;
    log.querySelector("summary").textContent = "";
    log.querySelector("div").replaceChildren();
    if (log.hidden) return;
    const describe = c => "Đêm " + c.round + " · " + playerName(c.targetId) + " — " + roles[c.role];
    log.querySelector("summary").textContent = "Kết quả soi · " + describe(checks.at(-1));
    for (const c of checks.slice(0, -1).reverse()) {
      const line = document.createElement("div");
      line.textContent = describe(c);
      log.querySelector("div").append(line);
    }
  }

  function phaseTitle(state) {
    return "Vòng " + state.round + " · " + phases[state.phase];
  }

  function updateRole() {
    const self = current.self;
    const { role, wolfIds } = self;
    const alive = current.players.find(p => p.id === self.id)?.alive;
    $("#role-label").textContent = role ? "Vai của bạn" : "Chế độ quan sát";
    $("#role").textContent = !role ? "Quản trò" : hidden ? "Đã ẩn" : roles[role];
    $("#role-art").replaceChildren(...(role && !hidden ? [portraits.badge(role)] : []));
    $("#privacy").hidden = !role;
    $("#privacy").textContent = hidden ? "Xem vai" : "Ẩn vai";
    $("#allies").textContent = "";
    if (wolfIds && !hidden) {
      const names = current.players.filter(p => wolfIds.includes(p.id)).map(p => p.name);
      $("#allies").textContent = names.length ? "Đồng đội · " + names.join(", ") : "Bạn là Sói duy nhất.";
    }
    if (role === "WITCH" && !hidden)
      $("#allies").textContent = "Cứu ×" + Number(self.healLeft) + " · Độc ×" + Number(self.poisonLeft);
    $("#hint").textContent = !role || hidden ? "" : alive ? instruction(self) :
      current.settings.deadChat ? "Bạn đã chết. Bạn có thể đọc chat làng và trò chuyện riêng với người chết." :
      "Bạn đã chết. Bạn chỉ có thể theo dõi ván.";
    interactions.pack(self, hidden);
    if (self.actions.includes("VOTE"))
      $("#hint").textContent = "Chọn một người khác còn sống. Bạn có thể đổi hoặc rút phiếu trước khi hết giờ.";
    showActions(self);
    showChecks(self.checks);
    const wolves = alive && !hidden && role === "WEREWOLF" && $("#waiting").dataset.time === "night";
    const speak = alive && (current.phase === "DISCUSS" || current.phase === "VOTE");
    $("#waiting").classList.toggle("wolf-chat", !!wolves);
    $("#chat-title").textContent = wolves ? "Kênh Sói · Riêng tư" : "Trò chuyện";
    const dead = interactions.inDeadChat();
    chat(wolves || speak || dead, dead ? "Nhắn riêng cho người chết…" :
      wolves ? "Nhắn riêng cho bầy Sói…" : speak ? "Nhập tin nhắn…" :
      current.phase === "FINISHED" ? "Ván đã kết thúc" : !role ? "Quản trò chỉ đọc" :
      !alive ? "Chế độ theo dõi" : "Chờ giờ thảo luận");
  }

  function chat(enabled, placeholder) {
    $("#text").disabled = $("#chat button").disabled = !enabled;
    $("#text").placeholder = placeholder;
  }

  function tick() {
    const left = Math.max(0, deadline - performance.now());
    const seconds = Math.ceil(left / 1000);
    $("#clock").classList.toggle("urgent", seconds <= 5 && seconds > 0);
    const pad = number => String(number).padStart(2, "0");
    $("#clock").textContent = pad(Math.floor(seconds / 60)) + ":" + pad(seconds % 60);
    $("#progress").style.transform = "scaleX(" + left / current.durationMs + ")";
    // Chỉ server quyết định khi nào chuyển pha.
    if (!left) {
      chat(false, "Đang chuyển pha…");
      for (const button of document.querySelectorAll(".pick, #choice-controls button, #skip")) button.disabled = true;
    }
  }

  function render(state, send) {
    sendCommand = send;
    hidden = hiddenGameId === state.gameId;
    if (current?.phaseId !== state.phaseId) $("#text").value = "";
    current = state;
    deadline = performance.now() + state.remainingMs;
    const night = state.phase === "NIGHT" || state.phase === "WITCH";
    $("#waiting").dataset.time = night ? "night" : "day";
    document.body.dataset.sky = night ? "night" : state.phase === "DAWN" ? "dawn" : "day";
    $("#waiting").dataset.phase = state.phase;
    $("#phase").hidden = false;
    $("#private").hidden = state.phase === "FINISHED";
    $("#round").textContent = "Vòng " + state.round;
    $("#phase-name").textContent = phases[state.phase];
    $("#night-result").hidden = !state.deaths || !!state.voteResult || state.phase === "VOTE";
    $("#night-result").textContent = state.deaths ? report(state) : "";
    $("#night-result").classList.toggle("loss", !!state.deaths?.length);
    $("#heal").disabled = $("#cancel-pick").disabled = false;
    interactions.render(state, send, publicName, winners, () => { updateRole(); tick(); });
    updateRole();
    showResults(state);
    showBallot();
    showHistory();
    tick();
    if (interval === null) interval = setInterval(tick, 100);
  }

  function reset() {
    interactions.reset();
    clearInterval(interval);
    interval = current = null;
    delete $("#waiting").dataset.time;
    delete $("#waiting").dataset.phase;
    delete document.body.dataset.sky;
    $("#role-art").replaceChildren();
    $("#waiting").classList.remove("wolf-chat");
    $("#chat-title").textContent = "Trò chuyện";
    $("#choice-controls").hidden = $("#night-result").hidden = true;
    $("#outcome").hidden = $("#vote-result").hidden = true;
    $("#ballot").hidden = $("#history").hidden = true;
    $("#history").open = false;
    $("#history div").replaceChildren();
    $("#winner").textContent = $("#reason").textContent = $("#vote-result").textContent = "";
    delete $("#outcome").dataset.winner;
    $("#heal").onclick = null;
    $("#heal").removeAttribute("aria-pressed");
    $("#choice").textContent = $("#hint").textContent = $("#heal").textContent = $("#night-result").textContent = "";
    showChecks([]);
    $("#checks").open = false;
    $("#phase").hidden = $("#private").hidden = true;
    $("#role").textContent = $("#allies").textContent = "";
    chat(true, "Nhập tin nhắn…");
  }

  $("#cancel-pick").onclick = () => choose("CANCEL", 0);
  $("#privacy").onclick = () => {
    if ($("#waiting").classList.contains("wolf-chat")) $("#text").value = "";
    hidden = !hidden;
    hiddenGameId = hidden ? current.gameId : null;
    updateRole();
    tick();
  };
  return { reset, render, receiveVotes, phaseTitle, report, voteReport };
})();

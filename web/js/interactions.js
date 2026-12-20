"use strict";

const interactions = (() => {
  const $ = selector => document.querySelector(selector);
  const labels = ["Đáng tin", "Nghi ngờ", "Nghi là Sói", "Tự nhận Tiên Tri", "Tự nhận Bảo Vệ", "Tự nhận Phù Thủy"];
  const notes = new Map();
  let state = null;
  let send;
  let refreshChat;
  let deadChannel = false;

  function line(parent, text, tag = "div") {
    const node = document.createElement(tag);
    node.textContent = text;
    parent.append(node);
    return node;
  }

  function display(id) {
    const p = state.players.find(player => player.id === id);
    return p ? "#" + p.seat + " " + p.name : "Chưa chọn";
  }

  function pack(self, hidden) {
    const box = $("#pack");
    box.replaceChildren();
    box.hidden = hidden || !self.wolfPicks || self.wolfPicks.length < 2;
    if (box.hidden) return;
    const picks = self.wolfPicks;
    const targets = new Set(picks.map(p => p.targetId).filter(Boolean));
    const different = targets.size > 1;
    const ready = !different && picks.every(p => p.targetId);
    box.dataset.ready = ready;
    line(box, different ? "Đang hòa · Hết giờ sẽ chọn ngẫu nhiên 1 trong 2 mục tiêu" :
      ready ? "Đã thống nhất mục tiêu" : "Bầy Sói · Đang chọn mục tiêu", "strong");
    for (const p of picks)
      line(box, (p.id === self.id ? "Bạn" : display(p.id)) + " → " + display(p.targetId));
  }

  function showSkip() {
    const skip = state.skip;
    $("#skip-panel").hidden = !skip;
    if (!skip) return;
    const me = state.players.find(p => p.id === state.self.id);
    const agreed = skip.seats.includes(me?.seat);
    $("#skip-count").textContent = skip.seats.length + "/" + skip.required + " đồng ý · Cần 75% người sống";
    const button = $("#skip");
    button.hidden = !me?.alive;
    button.disabled = false;
    button.textContent = agreed ? "Hủy đồng ý" : "Bỏ qua thảo luận";
    button.setAttribute("aria-pressed", String(agreed));
    button.onclick = () => send("game.skip", { gameId: state.gameId, phaseId: state.phaseId, agree: !agreed });
  }

  function receiveSkip(data) {
    if (!state?.skip || data.gameId !== state.gameId || data.phaseId !== state.phaseId) return;
    state.skip = data.skip;
    showSkip();
  }

  // Chỉ dựng nhật ký từ thông tin công khai mà server gửi cho cả phòng.
  function journal(publicName, winners) {
    const log = $("#journal div");
    $("#journal").hidden = false;
    log.replaceChildren();
    const results = { TIE: "Hòa phiếu", INSUFFICIENT: "Thiếu phiếu", NO_VOTES: "Không có phiếu" };
    const history = state.voteHistory || [];
    const name = p => "#" + p.seat + " " + (state.settings.revealOnDeath ? publicName(p) : p.name);
    if (state.winner) line(log, winners[state.winner], "strong");
    const rounds = [state.round, ...history.map(b => b.round).reverse()];
    for (const round of new Set(rounds)) {
      const vote = history.find(b => b.round === round);
      const group = document.createElement("section");
      log.append(group);
      line(group, "Đêm " + round + " · Ngôi làng chìm vào giấc ngủ", "b");
      if (round === state.round && ["NIGHT", "WITCH"].includes(state.phase)) continue;
      const deaths = state.players.filter(p => p.deathRound === round && p.seat !== vote?.eliminatedSeat);
      line(group, "Bình minh · " + (deaths.length ? deaths.map(name).join(", ") + " đã chết" : "Không ai chết"));
      if (vote?.skipped || (round === state.round && state.ballot?.skipped))
        line(group, "Đủ 75% đồng ý bỏ qua thảo luận");
      if (vote) {
        const out = state.players.find(p => p.seat === vote.eliminatedSeat);
        line(group, "Bỏ phiếu · " + (out ? name(out) + " bị treo cổ" : results[vote.status] + ", không ai bị loại"));
      }
    }
  }

  function noteFor(p) {
    const tile = $("#seats").children[p.seat - 1];
    tile.querySelector(".note")?.remove();
    tile.querySelector(".note-mark")?.remove();
    const note = notes.get(p.id);
    const button = line(tile, "✎", "button");
    button.className = "note";
    button.title = "Ghi chú riêng · " + p.name;
    button.setAttribute("aria-label", button.title);
    button.setAttribute("aria-haspopup", "dialog");
    if (note) {
      const mark = line(tile, note, "span");
      mark.className = "note-mark";
      mark.dataset.kind = labels.indexOf(note);
    }
    button.onclick = () => {
      $("#note-title").textContent = display(p.id);
      const options = $("#note-options");
      options.replaceChildren();
      for (const label of [...labels, "Xóa ghi chú"]) {
        const item = line(options, label, "button");
        item.className = "outline";
        item.setAttribute("aria-pressed", String(note === label));
        item.onclick = () => {
          if (labels.includes(label)) notes.set(p.id, label);
          else notes.delete(p.id);
          $("#note-dialog").close();
          noteFor(p);
        };
      }
      $("#note-dialog").showModal();
    };
  }

  function selectChat(dead) {
    if (dead !== deadChannel) $("#text").value = "";
    deadChannel = dead;
    $("#waiting").classList.toggle("dead-chat", dead);
    $("#village-tab").setAttribute("aria-pressed", String(!dead));
    $("#dead-tab").setAttribute("aria-pressed", String(dead));
    $("#messages").scrollTop = $("#messages").scrollHeight;
  }

  $("#note-close").onclick = () => $("#note-dialog").close();
  for (const id of ["#village-tab", "#dead-tab"]) {
    $(id).onclick = () => {
      selectChat(id === "#dead-tab");
      refreshChat();
    };
  }

  function render(next, command, publicName, winners, refresh) {
    if (state && (state.gameId !== next.gameId || state.self.id !== next.self.id)) reset();
    state = next;
    send = command;
    refreshChat = refresh;
    const me = state.players.find(p => p.id === state.self.id);
    const canChat = state.settings.deadChat && me && !me.alive && !state.winner;
    const first = $("#chat-tabs").hidden;
    $("#chat-tabs").hidden = !canChat;
    selectChat(Boolean(canChat && (first || deadChannel)));
    if (state.winner) $("#note-dialog").close();
    if (me && !state.winner)
      for (const p of state.players)
        if (p.id !== me.id) noteFor(p);
    showSkip();
    journal(publicName, winners);
  }

  function reset() {
    state = null;
    notes.clear();
    $("#note-dialog").close();
    $("#note-options").replaceChildren();
    $("#journal").open = false;
    $("#journal div").replaceChildren();
    $("#pack").replaceChildren();
    $("#pack").hidden = $("#journal").hidden = $("#skip-panel").hidden = $("#chat-tabs").hidden = true;
    selectChat(false);
  }

  return { render, reset, pack, receiveSkip, inDeadChat: () => deadChannel };
})();

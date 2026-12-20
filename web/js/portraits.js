"use strict";

const portraits = (() => {
  const faces = [
    ["Sói tuyết", "#98a3ea", "#6876bf", "wolf"],
    ["Cáo lửa", "#ff9951", "#d86738", "fox"],
    ["Mèo mun", "#645977", "#403953", "cat"],
    ["Thỏ bông", "#fff3de", "#dbc7df", "bunny"],
    ["Gấu nâu", "#cc8962", "#995044", "bear"],
    ["Gấu trúc", "#fff5df", "#e6cfc9", "panda"],
    ["Ếch xanh", "#97df83", "#57ae75", "frog"],
    ["Hổ con", "#ffc452", "#e38d38", "tiger"],
    ["Cún đốm", "#fff0cc", "#dfb790", "dog"],
    ["Heo hồng", "#ffb1be", "#ee819a", "pig"]
  ];
  const ink = "#28203f";
  const group = (color, d) => `<path fill="${color}" stroke="none" d="${d}"/>`;

  function ear(type, coat, shade) {
    if (type === "frog") return "";
    if (type === "bunny")
      return `<ellipse cx="31" cy="28" rx="11" ry="25" transform="rotate(-13 31 28)"/>
        <ellipse cx="31" cy="27" rx="5" ry="16" transform="rotate(-13 31 27)" fill="#ff9fb7" stroke="none"/>`;
    if (["bear", "panda", "tiger"].includes(type))
      return `<circle cx="23" cy="33" r="16" fill="${type === "panda" ? ink : coat}"/><circle cx="23" cy="33" r="9" fill="${type === "panda" ? "#493853" : "#f8a59c"}" stroke="none"/>`;
    if (type === "dog")
      return `<path fill="#b66c4a" d="M37 32Q13 12 6 52Q2 81 22 74L35 55Z"/>`;
    if (type === "pig")
      return `<path fill="${shade}" d="M39 34Q-4 9 17 57L27 44Z"/>`;
    return `<path d="M14 55Q5 39 12 14Q16 10 39 31L34 52"/>
      ${group(type === "cat" ? "#fbabac" : "#fba3a1","M18 44Q14 29 17 23L32 37Z")}`;
  }

  function face(type, coat, shade) {
    const ears = ear(type, coat, shade);
    const mirror = shape => shape + `<g transform="translate(100 0) scale(-1 1)">${shape}</g>`;
    const parts = {
      wolf: `${group("#eff4ff","M10 56Q24 71 40 62Q50 55 60 62Q76 71 90 56Q87 83 50 87Q12 84 10 56")}
        ${group(shade,"M36 31L50 45L65 31L50 35Z")}`,
      fox: mirror(group("#fff3d9","M11 53Q38 62 50 73L50 87Q18 86 11 53")),
      cat: mirror(`<path d="M18 59L5 55M20 65L7 69" stroke-width="3"/>`) +
        group("#f7e49c","M39 34Q50 45 57 32Q49 51 39 34"),
      bear: '<ellipse cx="50" cy="67" rx="22" ry="17" fill="#ffdaa6" stroke="none"/>',
      panda: mirror('<ellipse cx="30" cy="56" rx="14" ry="16" fill="#463652" stroke="none" transform="rotate(23 30 56)"/>'),
      tiger: group(ink,"M44 28H56L50 42ZM31 31L40 28L38 39ZM60 28L69 31L62 39ZM11 49L24 53L10 57ZM89 49L76 53L90 57ZM12 61L23 63L14 68ZM88 61L77 63L86 68Z") +
        '<ellipse cx="50" cy="69" rx="18" ry="13" fill="#ffecca" stroke="none"/>',
      dog: '<ellipse cx="31" cy="52" rx="16" ry="20" fill="#c7804e" stroke="none" transform="rotate(18 31 52)"/>',
      frog: mirror(`<circle cx="30" cy="40" r="18"/><circle cx="30" cy="40" r="12" fill="white" stroke="none"/>`)
    };
    const eye = `<g transform="translate(${type === "frog" ? 30 : 32} ${type === "frog" ? 40 : 54})">
      <ellipse rx="6" ry="8" fill="${ink}" stroke="${type === "cat" ? "#ffcb61" : type === "panda" ? "#fff" : ink}" stroke-width="2"/>
      <circle cx="-1.8" cy="-3" r="2.4" fill="white" stroke="none"/></g>
      <ellipse cx="23" cy="65" rx="6.2" ry="3.5" stroke="none" fill="#fa8794" opacity=".85"/>`;
    let mouth = `<path d="M45 60Q50 57 55 60Q50 68 45 60" fill="${ink}" stroke-width="2"/>
      <path d="M50 64Q46 73 40 67M50 64Q54 73 60 67" stroke-width="3" fill="none"/>`;
    if (type === "pig") mouth = `<ellipse cx="50" cy="65" rx="14" ry="10" fill="#f47f9e" stroke-width="3"/>
      <path d="M45 63V67M55 63V67"/>`;
    if (type === "frog") mouth = '<path d="M32 61Q50 78 68 61" fill="none"/>';
    return `<g stroke="${ink}" stroke-linejoin="round" stroke-linecap="round" stroke-width="4" fill="${coat}">
      <path fill="${shade}" d="M22 95Q24 72 50 72Q76 72 78 95Z"/>
      <path fill="#f45d62" d="M28 79Q50 94 72 79L64 93L45 98Z"/>
      ${mirror(ears)}
      <path fill="${shade}" d="M11 58Q11 27 50 27Q89 27 89 58Q92 87 50 88Q8 87 11 58Z"/>
      <path stroke="none" d="M13 57Q14 29 50 29Q85 29 87 55Q85 78 50 80Q13 78 13 57"/>
      ${parts[type] || ""}${mirror(eye)}${mouth}
      <path d="M22 40Q27 34 35 34" fill="none" stroke="#fff" opacity=".36" stroke-width="3"/>
      </g>`;
  }

  const signs = {
    WEREWOLF: '<path fill="#9b9ada" d="M13 52L7 14L33 32L50 23L67 32L93 14L87 52L94 64L50 91L6 64Z"/><path fill="#fff4d8" d="M16 52L43 65L50 56L57 65L84 52L76 70L50 89L24 70Z"/><path fill="#f66564" d="M23 40L42 50L33 54ZM77 40L58 50L67 54Z"/><path d="M43 68H57L50 74Z"/>',
    VILLAGER: '<path fill="#ffe5ad" d="M19 47H81V86H19Z"/><path fill="#f57a52" d="M5 50L50 10L95 50L84 57L50 29L16 57Z"/><path fill="#b76850" d="M39 86V65A11 11 0 0 1 61 65V86Z"/>',
    SEER: '<circle cx="50" cy="43" r="34" fill="#ad98ff"/><path fill="#ffce69" d="M31 73H69L80 88H20Z"/><path fill="#fff5db" d="M23 43Q50 14 77 43Q50 74 23 43Z"/><circle cx="50" cy="43" r="9" fill="#5e4ab8"/>',
    WITCH: '<path fill="#b5f5ef" d="M37 20H63V36Q98 55 75 81Q50 96 25 81Q2 55 37 36Z"/><path fill="#f681be" d="M23 55Q34 47 51 55T77 55Q83 82 50 83Q17 81 23 55Z"/><path fill="#ffc157" d="M32 10H68V23H32Z"/><circle cx="42" cy="65" r="4" fill="#fff" stroke="none"/>',
    GUARD: '<path fill="#62bcd0" d="M50 8L88 24Q87 75 50 94Q13 75 12 24Z"/><path fill="#ffda72" d="M50 24L56 40L74 42L60 54L64 71L50 62L36 71L40 54L26 42L44 40Z"/>'
  };
  function svg(content) {
    const icon = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    icon.setAttribute("viewBox","0 0 100 100");
    icon.setAttribute("aria-hidden","true");
    // Chỉ dùng hình vẽ cố định ở trên, không chèn tên hoặc dữ liệu chat.
    icon.innerHTML = content;
    return icon;
  }
  const art = faces.map(([, coat, shade, type]) => face(type, coat, shade));
  function avatar(id, selected) {
    const index = selected ? selected - 1 : (id - 1) % art.length;
    const icon = svg(art[index] || art[0]);
    icon.classList.add("portrait");
    return icon;
  }
  function badge(role) {
    return svg(`<g stroke="${ink}" stroke-linejoin="round" stroke-width="5">${signs[role] || ""}</g>`);
  }
  return { avatar, badge, names: faces.map(f => f[0]) };
})();

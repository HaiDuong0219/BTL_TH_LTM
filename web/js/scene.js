"use strict";

// Cảnh trang trí chỉ dùng hình học cục bộ. Mọi pha được lấy từ game.state.
(() => {
  let seed = 4062;
  function random() {
    seed = (seed * 16807) % 2147483647;
    return seed / 2147483647;
  }
  const repeat = (n, draw) => Array.from({ length: n }, (_, i) => draw(i)).join("");
  function hills(base, amplitude, color, count) {
    const height = x => base + amplitude * (Math.sin(x / 191) * .47 + Math.sin(x / 83) * .34);
    const path = repeat(85, i => `${i * 20 - 30},${height(i * 20 - 30)} `);
    const woods = repeat(count, i => {
      const x = i * 1680 / count - 40;
      const size = (.3 + random() * .9) * (base - 360) / 300;
      return `<use href="#pine" transform="translate(${x} ${height(x) + 8}) scale(${size})"/>`;
    });
    return `<g fill="var(--${color})"><polygon points="-40,930 ${path} 1640,930"/>${woods}</g>`;
  }

  const sky = document.querySelector("#valley");
  const stars = repeat(145, i => {
    const x = random() * 1600, y = random() * 510;
    const d = -random() * 6;
    return i % 8 ? `<circle cx="${x}" cy="${y}" r="${.5 + random() * 1.6}" opacity="${.4 + random() * .6}"/>` :
      `<use class="glint" href="#spark" x="${x}" y="${y}" style="animation-delay:${d}s"/>`;
  });
  const grass = repeat(130, i => `<use href="#tuft" transform="translate(${i * 13} ${821 + random() * 90}) scale(${.2 + random()})"/>`);
  const lights = repeat(30, () => `<circle class="glow" cx="${random() * 1600}" cy="${660 + random() * 230}" r="${1 + random() * 2}" style="animation-delay:${-random() * 8}s"/>`);

  sky.innerHTML = `<svg viewBox="0 0 1600 900" preserveAspectRatio="xMidYMax slice">
    <defs>
      <path id="spark" d="M0 -9Q1 -1 6 0Q1 1 0 9Q-1 1 -6 0Q-1 -1 0 -9"/>
      <path id="pine" d="M-4 4L-5 -24L-39 -18Q-25 -30 -17 -46L-32 -42Q-17 -58 -13 -72L-24 -68Q-6 -88 0 -116Q6 -89 23 -70L14 -72Q19 -55 33 -42L17 -46Q23 -31 40 -18L4 -24L4 4Z"/>
      <path id="tuft" d="M-14 0L-29 -25L-8 -13L-4 -39L6 -13L25 -28L15 1Z"/>
      <g id="cloud">
        <path d="M0 43Q21 30 58 30Q86 -4 125 16Q162 -26 228 12Q266 2 293 29Q345 27 364 43Z"/>
        <path d="M45 52H210L160 56H80Z"/>
      </g>
      <g id="hut" stroke-linejoin="round" stroke-width="4" stroke="var(--ink)">
        <path fill="var(--wall)" d="M0 0V-73L56 -124L116 -70V0Z"/>
        <path fill="var(--side)" d="M116 0V-72H179V0Z"/>
        <path fill="var(--roof)" d="M56 -129H135L195 -64H111Z"/>
        <path fill="var(--rim)" d="M-13 -67L56 -131L124 -67L115 -59L56 -111L-7 -56Z"/>
        <path fill="var(--roof)" d="M132 -111V-145H152V-89Z"/>
        <path fill="var(--rim)" d="M128 -151H156V-141H128Z"/>
        <path fill="var(--ink)" d="M42 0V-33A15 15 0 0 1 72 -33V0Z"/>
        <g fill="var(--light)">
          <circle cx="57" cy="-77" r="12"/>
          <path d="M10 -43H31V-17H10ZM84 -43H105V-17H84ZM130 -43H145V-17H130ZM155 -43H170V-17H155Z"/>
        </g>
        <path d="M57 -89V-65M45 -77H69M11 -31H30M84 -31H105M20 -42V-18M95 -42V-18" stroke-width="3"/>
      </g>
      <g id="lamp">
        <path fill="none" stroke="var(--front)" stroke-width="9" d="M0 0V-185Q0 -218 25 -216Q49 -216 49 -185M0 -147L38 -197"/>
        <path fill="var(--light)" stroke="var(--front)" stroke-width="7" d="M29 -174H69L61 -128H37Z"/>
        <path fill="var(--front)" d="M21 -172L49 -201L77 -172ZM44 -177H54V-129H44Z"/>
        <circle cx="49" cy="-150" r="75" fill="url(#halo)" class="stars"/>
      </g>
      <radialGradient id="halo"><stop stop-color="#ffd376" stop-opacity=".54"/><stop offset="1" stop-color="#ffa830" stop-opacity="0"/></radialGradient>
    </defs>
    <g fill="#fffae0" class="stars">${stars}</g>
    <g class="clouds" fill="var(--cloud)">
      <use href="#cloud" x="70" y="212"/><use href="#cloud" x="1170" y="270"/>
      <use href="#cloud" transform="translate(720 90) scale(.55)"/>
      <use href="#cloud" transform="translate(300 361) scale(1.6 .75)"/>
    </g>
    <g fill="var(--far)">
      <path d="M0 345L184 460L392 331L625 510L834 388L925 451L1154 306L1320 443L1600 346V790H0Z"/>
      <path fill="var(--ridge)" d="M0 345L184 460L392 331L304 450L351 437L229 531L0 500ZM834 388L925 451L1154 306L1074 427L1104 420L934 539L753 501Z"/>
    </g>
    ${hills(533, 91, "range", 148)}
    ${hills(613, 68, "woods", 106)}
    <g opacity=".83">
      ${repeat(17, i => `<use href="#hut" transform="translate(${80 + 89 * i} ${680 + random() * 43}) scale(${.34 + random() * .35})"/>`)}
    </g>
    ${hills(725, 70, "middle", 64)}
    <use href="#hut" transform="translate(168 772) scale(1.16)"/>
    <use href="#hut" transform="translate(1455 796) scale(-1.44 1.44)"/>
    <use href="#hut" transform="translate(1133 763) scale(.88)"/>
    <use href="#hut" transform="translate(396 779) scale(.8)"/>
    <path fill="var(--ground)" d="M0 695Q428 747 761 794Q1281 706 1600 751V900H0Z"/>
    <path fill="var(--path)" d="M560 754Q802 786 837 817Q861 848 800 900H615Q848 827 560 754"/>
    <g fill="var(--front)">
      <use href="#pine" transform="translate(48 798) scale(4.7 5.8)"/>
      <use href="#pine" transform="translate(171 832) scale(2.2 2.7)"/>
      <use href="#pine" transform="translate(1445 832) scale(2.5 3.8)"/>
      <use href="#pine" transform="translate(1553 823) scale(5 6.5)"/>
      <path d="M0 753Q315 791 609 874L709 900H0ZM1600 719Q1278 776 1004 900H1600Z"/>
      <use href="#lamp" transform="translate(333 848) scale(.9)"/>
      <use href="#lamp" transform="translate(1280 862) scale(-1 1)"/>
      ${grass}
    </g>
    <g fill="#fff2a3" class="stars">${lights}</g>
  </svg>`;
})();

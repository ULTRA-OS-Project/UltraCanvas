// The navigation: one menu open at a time, closed by Escape, by a click
// elsewhere and by following a link; the Menu button on narrow screens.
// Without this script every link is still there and every menu still opens.
(() => {
  const nav = document.getElementById('nav');
  const toggle = document.querySelector('.nav-toggle');
  const menus = [...nav.querySelectorAll('details')];
  const closeMenus = (except) => menus.forEach((m) => { if (m !== except) m.open = false; });
  const showNav = (open) => {
    nav.classList.toggle('open', open);
    toggle.setAttribute('aria-expanded', String(open));
  };
  document.documentElement.classList.add('js');
  toggle.addEventListener('click', () => showNav(!nav.classList.contains('open')));
  menus.forEach((m) => m.addEventListener('toggle', () => { if (m.open) closeMenus(m); }));
  nav.addEventListener('click', (e) => { if (e.target.closest('a')) { closeMenus(); showNav(false); } });
  document.addEventListener('click', (e) => { if (!nav.contains(e.target)) closeMenus(); });
  document.addEventListener('keydown', (e) => {
    if (e.key !== 'Escape') return;
    const open = menus.find((m) => m.open);
    if (open) { closeMenus(); open.querySelector('summary').focus(); }
    else if (nav.classList.contains('open')) { showNav(false); toggle.focus(); }
  });
})();

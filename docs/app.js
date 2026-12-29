(async function () {
  // Google Light / Dark Theme Toggle
  const root = document.documentElement;
  const toggleBtn = document.getElementById('theme-toggle');
  const toggleIcon = document.getElementById('theme-toggle-icon');
  const toggleLabel = document.getElementById('theme-toggle-label');
  const dmLogos = document.querySelectorAll('.dm-swap');

  function applyTheme(mode) {
    root.setAttribute('data-theme', mode);
    try { localStorage.setItem('themeir-site-theme', mode); } catch (_) {}
    if (mode === 'dark') {
      toggleIcon.innerHTML = '&#9728;';
      toggleLabel.textContent = 'Light';
      dmLogos.forEach(img => { img.src = img.dataset.darkSrc; });
    } else {
      toggleIcon.innerHTML = '&#9789;';
      toggleLabel.textContent = 'Dark';
      dmLogos.forEach(img => { img.src = img.dataset.lightSrc; });
    }
  }

  let saved = null;
  try { saved = localStorage.getItem('themeir-site-theme'); } catch (_) {}
  const prefersDark = window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches;
  applyTheme(saved || (prefersDark ? 'dark' : 'light'));

  if (toggleBtn) {
    toggleBtn.addEventListener('click', () => {
      const cur = root.getAttribute('data-theme') || 'light';
      applyTheme(cur === 'dark' ? 'light' : 'dark');
    });
  }

  // Load Bundled Themes Catalog
  const res = await fetch('themes.json');
  const themes = await res.json();

  const mockupList = document.getElementById('mockup-list');
  const mockupImg = document.getElementById('mockup-preview-img');
  const mockupTitle = document.getElementById('mockup-title');
  const mockupAuthor = document.getElementById('mockup-author');
  const grid = document.getElementById('themes-grid');
  const searchInput = document.getElementById('theme-search');

  function selectMockup(idx) {
    const t = themes[idx];
    if (!t) return;
    mockupImg.classList.add('is-switching');
    setTimeout(() => {
      mockupImg.src = t.preview;
      mockupTitle.textContent = t.title;
      mockupAuthor.textContent = `Creator: ${t.author} \u2022 Version ${t.version}`;
      mockupImg.classList.remove('is-switching');
    }, 140);
    document.querySelectorAll('.mockup-item').forEach((el, i) => {
      el.classList.toggle('selected', i === idx);
    });
  }

  themes.slice(0, 6).forEach((t, i) => {
    const item = document.createElement('div');
    item.className = 'mockup-item' + (i === 0 ? ' selected' : '');
    item.innerHTML = `<strong>${t.title}</strong><span>by ${t.author}</span>`;
    item.addEventListener('click', () => selectMockup(i));
    mockupList.appendChild(item);
  });

  // Smooth scroll-reveal choreography
  const revealObserver = ('IntersectionObserver' in window)
    ? new IntersectionObserver((entries, obs) => {
        entries.forEach(entry => {
          if (entry.isIntersecting) {
            entry.target.classList.add('is-visible');
            obs.unobserve(entry.target);
          }
        });
      }, { threshold: 0.08, rootMargin: '0px 0px -24px 0px' })
    : null;

  function observeReveals(container = document) {
    container.querySelectorAll('.section-header, .bento-card, .credit-card, .deepmind-banner, .install-card, .theme-card').forEach((el, idx) => {
      if (el.classList.contains('is-visible')) return;
      el.classList.add('reveal');
      el.style.transitionDelay = `${Math.min((idx % 4) * 55, 165)}ms`;
      if (revealObserver) {
        revealObserver.observe(el);
      } else {
        el.classList.add('is-visible');
      }
    });
  }

  function renderGrid(filter = '') {
    const q = filter.trim().toLowerCase();
    grid.innerHTML = '';
    themes
      .filter(t => !q || t.title.toLowerCase().includes(q) || t.author.toLowerCase().includes(q))
      .forEach((t, idx) => {
        const card = document.createElement('article');
        card.className = 'glass-card theme-card reveal';
        card.style.transitionDelay = `${Math.min((idx % 4) * 45, 135)}ms`;
        card.innerHTML = `
          <img class="theme-thumb" src="${t.preview}" alt="${t.title} preview" loading="lazy" />
          <div class="theme-card-body">
            <h3>${t.title}</h3>
            <p>by ${t.author} &bull; v${t.version}</p>
            <p style="margin-top:4px;font-size:0.76rem;color:var(--accent-blue);font-weight:500;">${t.source || "Avery's Drive"}</p>
          </div>
        `;
        grid.appendChild(card);
        if (revealObserver) {
          revealObserver.observe(card);
        } else {
          card.classList.add('is-visible');
        }
      });
  }

  searchInput.addEventListener('input', (e) => renderGrid(e.target.value));
  renderGrid();
  observeReveals();
})();

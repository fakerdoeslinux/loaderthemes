(async function () {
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
    mockupImg.src = t.preview;
    mockupTitle.textContent = t.title;
    mockupAuthor.textContent = `Creator: ${t.author} \u2022 Version ${t.version}`;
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

  function renderGrid(filter = '') {
    const q = filter.trim().toLowerCase();
    grid.innerHTML = '';
    themes
      .filter(t => !q || t.title.toLowerCase().includes(q) || t.author.toLowerCase().includes(q))
      .forEach(t => {
        const card = document.createElement('article');
        card.className = 'glass-card theme-card';
        card.innerHTML = `
          <img class="theme-thumb" src="${t.preview}" alt="${t.title} preview" loading="lazy" />
          <div class="theme-card-body">
            <h3>${t.title}</h3>
            <p>by ${t.author} &bull; v${t.version}</p>
            <p style="margin-top:4px;font-size:0.76rem;color:#2563eb;font-weight:500;">${t.source || "Avery's Drive"}</p>
          </div>
        `;
        grid.appendChild(card);
      });
  }

  searchInput.addEventListener('input', (e) => renderGrid(e.target.value));
  renderGrid();
})();

(function () {
  /* Which repository this page describes comes from docs/fork-config.js, so
   * a fork repoints itself in one place. The firmware itself is resolved by
   * firmware-source.js, which prefers the images this repository built
   * (declared by firmware/build.json).
   *
   * The hostname is still consulted, but only to refuse a claim the page
   * cannot back: if the site is served from a *different* clone's Pages host
   * than the configured one, the page must not present itself as that clone.
   */
  const CONFIG = window.ForkConfig;
  if (!CONFIG) throw new Error("docs/fork-config.js must load before main.js");

  const RESERVED_HOSTS = ["localhost", "127.0.0.1", "[::1]", ""];
  const host = window.location.hostname.toLowerCase();
  const isServedSite = window.location.protocol === "https:" || window.location.protocol === "http:";
  const isGithubPages = /\.github\.io$/i.test(host);
  const SELF_SLUG = isGithubPages
    ? `${host.replace(/\.github\.io$/i, "")}/${window.location.pathname.split("/")[1] || ""}`
    : null;

  /* The owner/repo this copy of the site belongs to. Serving from disk, or
   * from a host without a repository in it, keeps the configured one. */
  function detectRepoSlug() {
    if (!isServedSite || RESERVED_HOSTS.includes(host) || !SELF_SLUG) return CONFIG.slug;
    return SELF_SLUG;
  }

  /* A clone's page must say so, or its flashing page reads as the official
   * one while serving unreviewed firmware. */
  function isForkPage(slug) {
    return slug.toLowerCase() !== CONFIG.upstreamSlug.toLowerCase();
  }

  /* Every href the page points at its own repository goes through here. A
   * literal URL would survive a fork's rename and quietly send readers to the
   * old repository, which is exactly the bug this replaces. */
  const REPO_LINK_PATHS = {
    repo: "",
    releases: "/releases",
    wiki: "/wiki",
    discussions: "/discussions",
    upstream: "",
    issues: "/issues",
    flasher: "/tree/" + CONFIG.branch + "/tools/esp32-div-flasher",
    flashfile: "/tree/" + CONFIG.branch + "/Flash%20File",
    libraries: "/tree/" + CONFIG.branch + "/Libraries",
    precompiled: "/tree/" + CONFIG.branch + "/Pre-compiled%20Bin",
  };

  function applyRepoLinks() {
    document.querySelectorAll("[data-repo-link]").forEach((a) => {
      /* #dl-btn is owned by selectBoard, which points it at the actual image
       * (or at releases when there is none). Rewriting it here would send a
       * reader to the releases page even when the image is present. */
      if (a.id === "dl-btn") return;
      const kind = a.getAttribute("data-repo-link") || "repo";
      const path = REPO_LINK_PATHS[kind];
      if (path === undefined) return;
      const base = kind === "upstream" ? CONFIG.upstreamUrl : CONFIG.repoUrl;
      a.href = base + path;
    });
    document.querySelectorAll("[data-wiki-page]").forEach((a) => {
      const page = a.getAttribute("data-wiki-page");
      a.href = CONFIG.wikiUrl + (page ? "/" + page : "");
    });
    /* Site-absolute links in the copy (e.g. "open the web flasher") must point
     * at wherever this page is actually served from, not at a baked-in host. */
    document.querySelectorAll("[data-site-link]").forEach((a) => {
      const frag = a.getAttribute("data-site-link") || "";
      a.href = window.location.pathname + (frag ? "#" + frag : "");
    });
  }

  /* Images built by .github/workflows/pages-deploy.yml carry the commit they
   * came from. Anything else (upstream, or a stale copy of docs/) falls back
   * to the release-tag scheme the bundled files are named with. */
  const BUILD_URL = "firmware/build.json";
  const BUILD_TIMEOUT_MS = 2500;

  let repoSlug = detectRepoSlug();
  let REPO_API = CONFIG.apiUrl;
  let localBuild = null;
  let repoVersion = "1.7.2";
  let releaseAssets = {};
  let manifestBlobUrl = null;
  let firmwareReady = true;

  function sourceFor(board) {
    return FirmwareSource.resolveBoard(board, {
      localBuild,
      upstreamVersion: repoVersion,
    });
  }

  function formatCount(n) {
    if (n >= 10000) return `${Math.round(n / 1000)}k`;
    if (n >= 1000) return `${(n / 1000).toFixed(1).replace(/\.0$/, "")}k`;
    return String(n);
  }

  /* Which repository this page belongs to, said plainly, plus the commit the
   * firmware was built from when that is known. A page that cannot say where
   * its .bin came from is asking to be flashed blind. */
  function applyOrigin() {
    const badge = document.getElementById("page-origin");
    if (badge) {
      if (!isForkPage(repoSlug)) {
        badge.hidden = true;
      } else {
        badge.hidden = false;
        badge.textContent =
          localBuild && localBuild.commit
            ? `this clone · ${localBuild.version} · ${localBuild.short}`
            : `this clone · ${repoSlug}`;
      }
    }

    /* The release-derived version must not overwrite a build label: a build
     * that is not tagged has no release, and "v1.7.2" would then name
     * firmware that is not the one being served. */
    if (localBuild) {
      applyVersionLabel(localBuild.version);
    } else {
      applyVersionLabels();
    }
  }

  /* build.json is the only signal that these images were built here. Its
   * absence is normal on upstream, so a failure is silent, not an error. */
  async function detectLocalBuild() {
    try {
      const controller = new AbortController();
      const timer = setTimeout(() => controller.abort(), BUILD_TIMEOUT_MS);
      const res = await fetch(BUILD_URL, { signal: controller.signal, cache: "no-cache" });
      clearTimeout(timer);
      if (!res.ok) return null;
      return FirmwareSource.parseBuild(await res.json(), repoVersion);
    } catch {
      return null;
    }
  }

  function applyVersionLabel(label) {
    document.querySelectorAll("[data-repo-version]").forEach((el) => {
      el.textContent = label;
    });
  }

  function applyVersionLabels() {
    applyVersionLabel(`v${repoVersion}`);
  }

  function applyRepoStats(stars, forks) {
    const starsEl = document.getElementById("repo-stars");
    const forksEl = document.getElementById("repo-forks");
    if (starsEl) starsEl.textContent = formatCount(stars);
    if (forksEl) forksEl.textContent = formatCount(forks);
  }

  function setInstallManifest(boardKey, source) {
    if (!installBtn) return;
    if (manifestBlobUrl) URL.revokeObjectURL(manifestBlobUrl);
    const manifest = FirmwareSource.manifestFor(
      boardKey,
      source,
      FirmwareSource.prefixName(boardKey),
      window.location.href
    );
    manifestBlobUrl = URL.createObjectURL(new Blob([JSON.stringify(manifest)], { type: "application/json" }));
    installBtn.setAttribute("manifest", manifestBlobUrl);
  }

  function updateInstallVisibility() {
    if (!installBtn) return;
    const serialOk = "serial" in navigator;
    installBtn.style.display = serialOk && firmwareReady ? "" : "none";
  }

  /* Incremented on every firmware check. A result that arrives after a newer
   * selection has started is stale and must be discarded, not written: two
   * checks run concurrently at load (initial selection, then the one after
   * the repository sync), and whichever resolves last used to win. */
  let firmwareCheckSeq = 0;

  async function checkFirmware(source) {
    const warn = document.getElementById("fw-stale-warn");
    const releaseLink = document.getElementById("release-dl-link");

    /* A locally built image is served from this site only; there is no
     * release to fall back to, and the link must not point at upstream's. */
    const releaseUrl = source.releaseName ? releaseAssets[source.releaseName] : null;

    const seq = ++firmwareCheckSeq;
    let ready;
    try {
      ready = (await fetch(source.binPath, { method: "HEAD" })).ok;
    } catch {
      ready = false;
    }
    if (seq !== firmwareCheckSeq) return ready;   // superseded; do not paint

    firmwareReady = ready;

    /* The warning says the image is not on this site and offers a release
     * instead. It must only appear when that is true: a locally built image
     * IS on this site, and hiding the install button behind a false "isn't
     * on this site yet" is the worst possible failure for a flasher. */
    if (warn) warn.hidden = firmwareReady || source.mode === "local";
    if (releaseUrl) {
      releaseLink.href = releaseUrl;
    } else {
      releaseLink.href = `https://github.com/${repoSlug}`;
      releaseLink.textContent = `build firmware from ${repoSlug}`;
    }
    updateInstallVisibility();
    return firmwareReady;
  }

  /* —— Mobile nav —— */
  const burger = document.getElementById("nav-burger");
  const links = document.getElementById("nav-links");

  burger?.addEventListener("click", () => links?.classList.toggle("is-open"));
  links?.addEventListener("click", (e) => {
    if (e.target.tagName === "A") {
      links.classList.remove("is-open");
      const href = e.target.getAttribute("href");
      if (href?.startsWith("#") && href.length > 1) {
        e.preventDefault();
        document.querySelector(href)?.scrollIntoView({ behavior: "smooth" });
      }
    }
  });

  /* —— Scroll reveal —— */
  const revealEls = document.querySelectorAll("[data-reveal]");
  if ("IntersectionObserver" in window) {
    const io = new IntersectionObserver(
      (entries) => {
        entries.forEach((entry) => {
          if (entry.isIntersecting) {
            entry.target.classList.add("is-in");
            io.unobserve(entry.target);
          }
        });
      },
      { threshold: 0.15 }
    );
    revealEls.forEach((el) => io.observe(el));
  } else {
    revealEls.forEach((el) => el.classList.add("is-in"));
  }

  /* —— Flasher board picker —— */
  const picker = document.getElementById("board-picker");
  const installBtn = document.getElementById("install-btn");
  const dlBtn = document.getElementById("dl-btn");
  const fwName = document.getElementById("fw-name");
  const fwMeta = document.getElementById("fw-meta");
  const esptoolCmd = document.getElementById("esptool-cmd");
  const startEsptoolCmd = document.getElementById("start-esptool-cmd");

  function updateEsptoolCommands(board, fileName) {
    const cmd =
      `esptool.py --chip ${board.dataset.esptool} --baud 921600 write_flash 0x0 ${fileName}`;
    if (esptoolCmd) esptoolCmd.textContent = cmd;
    if (startEsptoolCmd) startEsptoolCmd.textContent = cmd;
  }

  function selectBoard(board) {
    const boardKey = board.dataset.board;
    const source = sourceFor(boardKey);
    const releaseUrl = source.releaseName ? releaseAssets[source.releaseName] : null;

    picker.querySelectorAll(".board").forEach((b) => b.classList.remove("is-active"));
    board.classList.add("is-active");

    setInstallManifest(boardKey, source);

    if (dlBtn) {
      dlBtn.href = source.binPath;
      dlBtn.removeAttribute("target");
      dlBtn.removeAttribute("rel");
    }

    checkFirmware(source).then((ok) => {
      if (!ok && releaseUrl && dlBtn) {
        dlBtn.href = releaseUrl;
        dlBtn.target = "_blank";
        dlBtn.rel = "noopener";
      }
    });

    if (fwName) fwName.textContent = source.fileName;
    if (fwMeta) {
      const origin = source.mode === "local" ? ` · built ${source.version}` : "";
      fwMeta.textContent =
        `${board.dataset.chip} · ${board.dataset.size} · complete image (bootloader + partitions + app)${origin}`;
    }
    updateEsptoolCommands(board, source.fileName);
  }

  picker?.addEventListener("click", (e) => {
    const board = e.target.closest(".board");
    if (board) selectBoard(board);
  });

  const defaultBoard = picker?.querySelector(".board.is-active");
  if (defaultBoard) selectBoard(defaultBoard);

  /* —— Copy esptool command —— */
  const copyCmd = document.getElementById("copy-cmd");
  copyCmd?.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(esptoolCmd?.textContent || "");
      copyCmd.innerHTML = '<i class="ti ti-check"></i>';
      setTimeout(() => (copyCmd.innerHTML = '<i class="ti ti-copy"></i>'), 1600);
    } catch {
      copyCmd.innerHTML = '<i class="ti ti-x"></i>';
      setTimeout(() => (copyCmd.innerHTML = '<i class="ti ti-copy"></i>'), 1600);
    }
  });

  const startCopyCmd = document.getElementById("start-copy-cmd");
  startCopyCmd?.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(startEsptoolCmd?.textContent || "");
      startCopyCmd.innerHTML = '<i class="hn hn-check"></i>';
      setTimeout(() => (startCopyCmd.innerHTML = '<i class="hn hn-copy"></i>'), 1600);
    } catch {
      startCopyCmd.innerHTML = '<i class="hn hn-times-circle"></i>';
      setTimeout(() => (startCopyCmd.innerHTML = '<i class="hn hn-copy"></i>'), 1600);
    }
  });

  /* —— Get started tabs —— */
  const startTabs = document.getElementById("start-tabs");

  function activateStartTab(id) {
    if (!startTabs || !id) return;
    const tab = startTabs.querySelector(`.start-tab[data-tab="${id}"]`);
    if (!tab) return;
    startTabs.querySelectorAll(".start-tab").forEach((t) => {
      const active = t === tab;
      t.classList.toggle("is-active", active);
      t.setAttribute("aria-selected", active ? "true" : "false");
    });
    startTabs.querySelectorAll(".start-panel").forEach((panel) => {
      const active = panel.dataset.panel === id;
      panel.classList.toggle("is-active", active);
      panel.hidden = !active;
    });
    tab.focus({ preventScroll: true });
  }

  startTabs?.addEventListener("click", (e) => {
    const tab = e.target.closest(".start-tab");
    if (!tab || tab.classList.contains("is-active")) return;
    activateStartTab(tab.dataset.tab);
  });

  document.querySelectorAll("[data-start-tab]").forEach((link) => {
    link.addEventListener("click", (e) => {
      e.preventDefault();
      const id = link.dataset.startTab;
      document.getElementById("start")?.scrollIntoView({ behavior: "smooth" });
      activateStartTab(id);
    });
  });

  /* —— Web Serial support warning —— */
  if (!("serial" in navigator)) {
    document.getElementById("browser-warn")?.classList.add("is-visible");
  }
  updateInstallVisibility();

  /* —— GitHub repo sync —— */
  async function syncRepo() {
    localBuild = await detectLocalBuild();
    applyRepoLinks();
    applyOrigin();

    try {
      const calls = [fetch(REPO_API)];
      /* A build of this clone may have no release at all. Asking for the
       * "latest release" then 404s, which is not an error worth reporting;
       * skipping the request keeps the console clean and the page fast. */
      if (!localBuild) calls.push(fetch(`${REPO_API}/releases/latest`));
      const [repoRes, releaseRes] = await Promise.all(calls);

      if (repoRes.ok) {
        const repo = await repoRes.json();
        applyRepoStats(repo.stargazers_count, repo.forks_count);
      }

      if (releaseRes?.ok) {
        const release = await releaseRes.json();
        repoVersion = release.tag_name.replace(/^v/i, "");
        releaseAssets = {};
        for (const asset of release.assets || []) {
          if (asset.name.endsWith(".bin")) releaseAssets[asset.name] = asset.browser_download_url;
        }
        applyVersionLabels();
        const releasesLink = document.getElementById("releases-link");
        if (releasesLink && release.html_url) releasesLink.href = release.html_url;
      } else if (!releaseRes && localBuild) {
        document.getElementById("releases-link")?.setAttribute(
          "href",
          `https://github.com/${repoSlug}/releases`
        );
      }
    } catch {
      /* keep static fallbacks */
    }

    const activeBoard = picker?.querySelector(".board.is-active") || picker?.querySelector(".board");
    if (activeBoard) selectBoard(activeBoard);
  }

  syncRepo();

  /* —— Video playlist grid —— */
  const PLAYLIST_VIDEOS = [
    { id: "2YumcTh3O7s", title: "ESP32-DIV Full Guide | The Open Source Flipper Zero Alternative" },
    { id: "wuQRoT1DsFM", title: "ESP32-DIV | Passive Wi-Fi Monitoring" },
    { id: "BlE0nNkenzE", title: "I Built Something Better Than Flipper | ESP32-DIV v2" },
    { id: "B7bdqAX_2_g", title: "Your Garage Door is NOT Safe!!" },
    { id: "HJAaVReDNLY", title: "I can trick my phone using the ESP32-DIV" },
    { id: "vEVc0dKLNsk", title: "It's pure chaos, DON'T DO THIS!!" },
    { id: "Yanvy01yz60", title: "I Fixed ESP32-DIV. and It's Better Than Ever | Part 2" },
    { id: "GqUX6TgbHEU", title: "Why I Hated My ESP32-DIV. and How I'm Fixing It | Part 1" },
    { id: "jjO6Zj0ANJY", title: "Sub-GHz Replay Attack in action with ESP32-DIV" },
    { id: "fTTjPQxpWMk", title: "ESP32-DIV Deauther" },
    { id: "yBsFysaAPms", title: "ESP32-DIV" },
    { id: "VxIagLUt2NU", title: "It shouldn't be this easy!" },
    { id: "0ckOLswa9kI", title: "ESP32-DIV in Action" },
  ];

  const videoPlayer = document.getElementById("video-player");
  const videoGrid = document.getElementById("video-grid");

  function setActiveVideo(id) {
    if (videoPlayer) {
      videoPlayer.src = `https://www.youtube.com/embed/${id}?rel=0&autoplay=1`;
    }
    videoGrid?.querySelectorAll(".video-card").forEach((card) => {
      card.classList.toggle("is-active", card.dataset.id === id);
    });
  }

  if (videoGrid && PLAYLIST_VIDEOS.length) {
    videoGrid.innerHTML = PLAYLIST_VIDEOS.map(
      (v, i) => `
        <button type="button" class="video-card${i === 0 ? " is-active" : ""}" data-id="${v.id}" aria-label="${v.title}">
          <span class="video-card__thumb">
            <img src="https://i.ytimg.com/vi/${v.id}/mqdefault.jpg" alt="" loading="lazy" width="320" height="180" />
            <span class="video-card__play" aria-hidden="true">▶</span>
          </span>
          <span class="video-card__title">${v.title}</span>
        </button>`
    ).join("");

    videoGrid.addEventListener("click", (e) => {
      const card = e.target.closest(".video-card");
      if (card?.dataset.id) setActiveVideo(card.dataset.id);
    });

    syncVideoLayout();
    requestAnimationFrame(syncVideoLayout);
    window.addEventListener("resize", syncVideoLayout);
    window.addEventListener("load", syncVideoLayout);
    if ("ResizeObserver" in window) {
      const frame = document.querySelector(".video__frame");
      if (frame) new ResizeObserver(syncVideoLayout).observe(frame);
    }
  }

  function syncVideoLayout() {
    const frame = document.querySelector(".video__frame");
    const grid = document.getElementById("video-grid");
    const side = document.querySelector(".video__side");
    if (!frame || !grid || !side || window.innerWidth <= 900) {
      grid.style.removeProperty("height");
      side?.style.removeProperty("height");
      return;
    }
    const h = frame.offsetHeight;
    side.style.height = `${h}px`;
    grid.style.height = `${h}px`;
  }
})();

// Build a local table of contents from the rendered Markdown headings.
(() => {
  const body = document.getElementById("document-body");
  const toc = document.getElementById("on-page");
  const links = document.getElementById("on-page-links");
  if (!body || !toc || !links) return;
  const headings = body.querySelectorAll("h2[id]");
  if (headings.length > 1) {
    for (const heading of headings) {
      const item = document.createElement("li");
      const link = document.createElement("a");
      link.href = "#" + encodeURIComponent(heading.id);
      link.textContent = heading.textContent;
      item.appendChild(link);
      links.appendChild(item);
    }
    toc.hidden = false;
  }

  // Preserve native table semantics and allow wide technical tables to scroll.
  for (const table of body.querySelectorAll("table")) {
    const wrapper = document.createElement("div");
    wrapper.className = "table-scroll";
    table.before(wrapper);
    wrapper.appendChild(table);
  }

  // The contents remain available without JavaScript; collapse initially on phones.
  const menu = document.querySelector(".sidebar-menu");
  if (menu && window.matchMedia("(max-width: 850px)").matches) {
    menu.open = false;
  }
})();

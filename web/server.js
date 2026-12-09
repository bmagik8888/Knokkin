/* Tiny static server so the mockup can be previewed from this folder. */
const ROOT = import.meta.dir;

Bun.serve({
  hostname: "127.0.0.1",
  port: 4173,
  async fetch(req) {
    const url = new URL(req.url);
    let p = decodeURIComponent(url.pathname);

    /* dev only: export.html saves each rendered street here */
    if (req.method === "POST" && p === "/__save") {
      // the file keeps the theme's own name, so it can be dropped into the plugin as it is
      const name = (url.searchParams.get("name") || "").replace(/[^a-z0-9 .'&()_-]/gi, "").trim();
      if (!name || name.includes("..")) return new Response("bad name", { status: 400 });
      await Bun.write(ROOT + "/assets/scenes/export/" + name, await req.arrayBuffer());
      return new Response("ok");
    }

    if (p === "/") p = "/index.html";
    const file = Bun.file(ROOT + p);
    if (await file.exists()) {
      return new Response(file, { headers: { "cache-control": "no-store" } });
    }
    return new Response("not found", { status: 404 });
  }
});

console.log("mockup on http://127.0.0.1:4173");

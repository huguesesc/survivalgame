"""Loopback-only static server for the Gémenos review bundle."""
import argparse
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import webbrowser

ROOT = Path(__file__).resolve().parents[2]
PAGE = "/tools/graybox_viewer/index.html"
MIME = {
    ".glb": "model/gltf-binary", ".geojson": "application/geo+json",
    ".json": "application/json", ".js": "text/javascript", ".css": "text/css",
    ".html": "text/html",
}

VIEWER = "/tools/graybox_viewer/"
TRACE = VIEWER + "sample_trace_60m.json"
FILES = {"index.html", "styles.css", "app.js", "scene.js", "preview.js", "inventory_hud.js",
         "explore.js", "ecology_layer.js", "navigation.js", "inspector.js", "replay.js", "replay_panel.js"}
PILOT = "/data/gemenos_pilot/"
DATA = {"preview.glb", "manifest.json", "landmarks.geojson", "buildings.json",
        "building_templates.json", "ecology_zones.json", "roads_trails.json", "waterways.json"}
ROUTES = {TRACE} | {VIEWER + name for name in FILES} | {PILOT + name for name in DATA}


class ViewerHandler(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map, **MIME}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def end_headers(self):
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        super().end_headers()

    def send_head(self):
        hosts = self.headers.get_all("Host", [])
        if (self.client_address[0] != "127.0.0.1" or len(hosts) != 1 or
                not re.fullmatch(r"(?:127[.]0[.]0[.]1|localhost)(?::[0-9]{1,5})?", hosts[0], re.I)):
            self.send_error(403)
            return None
        if self.path == "/":
            self.send_response(302)
            self.send_header("Location", PAGE)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return None
        # Match literal routes before SimpleHTTPRequestHandler can normalize dot
        # segments or decode escapes. The trace alias never accepts a filename.
        if self.path == "/api/trace":
            self.path = TRACE
        if self.path not in ROUTES:
            self.send_error(404)
            return None
        path = ROOT / self.path[1:]
        if not path.is_file() or path.resolve() != path:
            self.send_error(404)
            return None
        return super().send_head()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765, help="0 selects a free port")
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", args.port), ViewerHandler) as server:
        url = f"http://127.0.0.1:{server.server_port}{PAGE}"
        print(url, flush=True)
        if not args.no_browser:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()

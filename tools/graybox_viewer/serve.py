"""Loopback-only static server for the Gémenos review bundle."""
import argparse
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit
import webbrowser

ROOT = Path(__file__).resolve().parents[2]
PAGE = "/tools/graybox_viewer/index.html"
MIME = {
    ".glb": "model/gltf-binary", ".geojson": "application/geo+json",
    ".json": "application/json", ".js": "text/javascript", ".css": "text/css",
    ".html": "text/html",
}


class ViewerHandler(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map, **MIME}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def send_head(self):
        # Resolve against the checkout even when launched from another directory.
        # Exclude raw inputs, other repository files and directory listings.
        if urlsplit(self.path).path == "/":
            self.send_response(302)
            self.send_header("Location", PAGE)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return None
        path = Path(self.translate_path(self.path)).resolve()
        allowed = {
            ROOT / "tools/graybox_viewer": {".html", ".js", ".css"},
            ROOT / "data/gemenos_pilot": {".glb", ".geojson", ".json"},
        }
        if path.suffix not in allowed.get(path.parent, ()) or not path.is_file():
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

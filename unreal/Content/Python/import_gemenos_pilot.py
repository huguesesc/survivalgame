"""UE Editor Python entry point for the repository's Gémenos importer."""
import sys
from pathlib import Path

_tools = str(Path(__file__).resolve().parents[3] / "tools")
if _tools not in sys.path:
    sys.path.insert(0, _tools)

from ue_importer.import_gemenos_pilot import *  # noqa: F401,F403,E402
from ue_importer.import_gemenos_pilot import _decode_png16  # noqa: F401,E402

if __name__ == "__main__":
    main()

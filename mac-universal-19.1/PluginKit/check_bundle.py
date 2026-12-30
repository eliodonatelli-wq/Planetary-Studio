"""Exercise the packaged launcher in an empty, temporary user profile."""
import json
import sys
import tempfile
from pathlib import Path

resources = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(resources / "PluginKit"))
import manage

with tempfile.TemporaryDirectory(dir=sys.argv[2]) as work:
    home = Path(work) / "Test Home"
    manage.manage(home, "install")
    source, cache, _, _ = manage.targets(home)
    tools = manage.tools(cache)
    if len({item["name"] for item in tools}) != 72 or manage.tools(source) != tools:
        raise RuntimeError("Unexpected MCP tool list")
    for path in (".codex-plugin/plugin.json", "assets/planetary-studio.png",
                 "skills/planetary-stacking-plugin-test/SKILL.md",
                 "skills/planetary-stacking-plugin-test/references/colore.md"):
        if not (cache / path).stat().st_size:
            raise RuntimeError(path)
    config = json.loads((cache / "mcp.json").read_bytes())
    command = config["mcpServers"]["planetary-mcp09"]["command"]
    if Path(command) != source / "runtime/bin/python3.12":
        raise RuntimeError("The installed command must use the private runtime")
    manage.manage(home, "remove")
    if cache.exists() or source.exists():
        raise RuntimeError("Plugin removal failed")

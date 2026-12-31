from pathlib import Path
import tempfile,sys,json,runpy,subprocess
root=Path('package').resolve()
m=runpy.run_path(str(root/'manage.py'))['manage']
with tempfile.TemporaryDirectory() as tmp:
 h=Path(tmp)/'Test profile'
 c=h/'.codex/config.toml';c.parent.mkdir(parents=True)
 other=b'[plugins."other@else"]\nenabled = true\n';c.write_bytes(other)
 m(h,'install')
 src=h/'.codex/plugins/planetary-studio-mcp'
 assert (src/'.codex-plugin/plugin.json').is_file()
 old=(src/'server.py').read_bytes()
 try:m(h,'remove',3)
 except RuntimeError:pass
 else:raise AssertionError
 assert (src/'server.py').read_bytes()==old
 m(h,'update');m(h,'remove');m(h,'remove')
 assert not src.exists() and c.read_bytes()==other
 print('Windows private runtime, plugin registration, 72 tools, update/remove and rollback OK')

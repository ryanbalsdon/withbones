"""Pack the local viewer into one portable file for offline use."""
from base64 import b64encode
from pathlib import Path
from json import dumps

dist = Path('dist')
engine = (dist/'engine.js').read_text()
rig = dumps((dist/'dino.sand').read_text())
image = b64encode((dist/'dino_red.png').read_bytes()).decode()
page = (dist/'index.html').read_text()
view = (dist/'view.js').read_text()
view = view.replace("'dino_red.png'", "'data:image/png;base64," + image + "'")
view = view.replace("fetch('dino.sand').then(r=>r.text())", rig)
for name, code in [('engine', engine), ('view', view)]:
    page = page.replace(f'<script src="{name}.js"></script>', f'<script>{code}</script>')
Path('red-dino.html').write_text(page)

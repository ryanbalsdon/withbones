"""Pack the local viewer into one portable file for offline use."""
from base64 import b64encode
from pathlib import Path
from json import dumps

dist = Path('dist')
engine = (dist/'engine.js').read_text()
rig = dumps((dist/'dino.json').read_text())
font = b64encode((dist/'TitanOne-Regular.ttf').read_bytes()).decode()
page = (dist/'index.html').read_text()
view = (dist/'view.js').read_text()
for name in ['dino_red.png', 'particle.png']:
    image = b64encode((dist/name).read_bytes()).decode()
    view = view.replace(f"'{name}'", f"'data:image/png;base64,{image}'")
view = view.replace("fetch('dino.json').then(r=>r.text())", rig)
view = view.replace("'TitanOne-Regular.ttf'", "'data:font/ttf;base64," + font + "'")
for name, code in [('engine', engine), ('view', view)]:
    page = page.replace(f'<script src="{name}.js"></script>', f'<script>{code}</script>')
Path('red-dino.html').write_text(page)

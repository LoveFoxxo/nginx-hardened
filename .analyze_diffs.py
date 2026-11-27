from pathlib import Path
import difflib

root = Path(__file__).resolve().parent
base = root / '.upstream' / 'src'
current = root / 'src'
rows = []
for old in base.rglob('*'):
    if not old.is_file():
        continue
    rel = old.relative_to(base)
    new = current / rel
    if not new.is_file():
        continue
    try:
        a = old.read_text(encoding='utf-8').splitlines()
        b = new.read_text(encoding='utf-8').splitlines()
    except UnicodeDecodeError:
        continue
    if a == b:
        continue
    added = deleted = replaced = 0
    samples = []
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == 'equal':
            continue
        deleted += i2 - i1
        added += j2 - j1
        if tag == 'replace':
            replaced += 1
        lines = [line.strip() for line in b[j1:j2] if line.strip()]
        if lines and len(samples) < 3:
            samples.append(' | '.join(lines)[:300])
    if added or replaced:
        rows.append((str(rel), added, deleted, replaced, samples))
rows.sort(key=lambda row: (row[1] == 0, row[0]))
with (root / '.diff-summary.txt').open('w', encoding='utf-8') as out:
    for rel, added, deleted, replaced, samples in rows:
        out.write(f'{rel}\t+{added}\t-{deleted}\treplacements={replaced}\n')
        for sample in samples:
            out.write(f'  {sample}\n')
print(f'{len(rows)} files with additions or replacements')

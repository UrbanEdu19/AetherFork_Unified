"""Writes animations.html: Hot CofVIe's animation library (animations.tsv) as one local page with a search box
(all words must match, as the in-game search) and a category filter. Nothing is fetched; open it in a browser.

Usage: python -I anim_list_html.py <animations.tsv> <animations.html>
"""
import html
import json
import sys

WHO = {"a": "Anyone", "m": "Man", "f": "Woman", "j": "Jason", "l": "Lucia", "p": "Two people"}


def main(src, dst):
    rows = []
    for line in open(src, encoding="utf-8"):
        if line.startswith("#"):
            continue
        f = line.rstrip("\n").split("\t")
        if len(f) < 7:
            continue
        f += [""] * (11 - len(f))
        cat, group, label, who, mode, d, c, d2, c2, secs, _place = f[:11]
        rows.append([cat, group, label, WHO.get(who, who), mode, secs, d, c + (" + " + c2 if who == "p" and c2 else "")])
    cats = []
    for r in rows:
        if r[0] not in cats:
            cats.append(r[0])
    page = """<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>Hot CofVIe animations</title>
<style>
body{font:14px system-ui,sans-serif;margin:0;background:#111216;color:#e8e8ee}
header{position:sticky;top:0;background:#1b1c22;padding:10px 14px;display:flex;gap:10px;align-items:center;flex-wrap:wrap;border-bottom:2px solid #ec4899}
input,select{font:inherit;padding:6px 8px;background:#26272f;color:#fff;border:1px solid #3a3b45;border-radius:4px}
input{width:340px}#n{color:#aaa}
table{border-collapse:collapse;width:100%}th,td{padding:4px 8px;text-align:left;border-bottom:1px solid #24252c;vertical-align:top}
th{position:sticky;top:52px;background:#1b1c22;font-weight:600}td.s{color:#8a8a96;font-size:12px;word-break:break-all}
tr:hover td{background:#1d1e25}
</style></head><body>
<header><b>Hot CofVIe animations</b>
<input id="q" placeholder="Search (all words): bil fun, kiss, lucia sit..." autofocus>
<select id="c"><option value="">All categories</option>@@CATS@@</select>
<span id="n"></span></header>
<table><thead><tr><th>Category</th><th>Group</th><th>Name</th><th>For</th><th>Plays</th><th>s</th><th>Game dictionary / clip</th></tr></thead>
<tbody id="b"></tbody></table>
<script>
const R=@@ROWS@@;
const norm=s=>s.toLowerCase().replace(/[^a-z0-9]+/g,' ');
const T=R.map(r=>norm(r.join(' ')));
const q=document.getElementById('q'),c=document.getElementById('c'),b=document.getElementById('b'),n=document.getElementById('n');
function esc(s){return s.replace(/[&<>]/g,x=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[x]))}
function draw(){const w=norm(q.value).split(' ').filter(x=>x);const cat=c.value;let out=[],k=0;
for(let i=0;i<R.length;i++){const r=R[i];if(cat&&r[0]!==cat)continue;if(w.some(x=>T[i].indexOf(x)<0))continue;k++;
if(out.length<2000)out.push('<tr><td>'+esc(r[0])+'</td><td>'+esc(r[1])+'</td><td>'+esc(r[2])+'</td><td>'+r[3]+'</td><td>'+r[4]+'</td><td>'+r[5]+'</td><td class=s>'+esc(r[6])+'<br>'+esc(r[7])+'</td></tr>')}
b.innerHTML=out.join('');n.textContent=k+' of '+R.length+(k>2000?' (first 2000 shown)':'')}
q.oninput=draw;c.onchange=draw;draw();
</script></body></html>
""".replace("@@CATS@@", "".join('<option>%s</option>' % html.escape(x) for x in cats)).replace(
        "@@ROWS@@", json.dumps(rows, ensure_ascii=False).replace("</", r"<\/"))
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write(page)
    print("%d animations -> %s" % (len(rows), dst))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])

"""Minimal s-expression reader/writer for KiCad files."""
import re
_tok = re.compile(r'\s*(\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+)')
class Q(str):
    """A quoted string atom."""
def parse(text):
    stack = [[]]
    for m in _tok.finditer(text):
        t = m.group(1)
        if t == '(':
            new = []; stack[-1].append(new); stack.append(new)
        elif t == ')':
            stack.pop()
        elif t[0] == '"':
            stack[-1].append(Q(t[1:-1].replace('\\"', '"').replace('\\\\', '\\')))
        else:
            stack[-1].append(t)
    return stack[0][0]
def dump(e, ind=0):
    if isinstance(e, Q):
        return '"' + e.replace('\\', '\\\\').replace('"', '\\"') + '"'
    if not isinstance(e, list):
        return str(e)
    if all(not isinstance(x, list) for x in e):
        return '(' + ' '.join(dump(x) for x in e) + ')'
    pad = '\t' * (ind + 1)
    out = '(' + dump(e[0])
    for x in e[1:]:
        if isinstance(x, list):
            out += '\n' + pad + dump(x, ind + 1)
        else:
            out += ' ' + dump(x)
    return out + '\n' + '\t' * ind + ')'
def find(e, key):
    return [x for x in e[1:] if isinstance(x, list) and x and x[0] == key]
def first(e, key):
    r = find(e, key)
    return r[0] if r else None

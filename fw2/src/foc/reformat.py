import sys

inlines = sys.stdin.read().splitlines()
outlines = []

for inline in inlines:
    x,y = inline.rstrip('\\').rstrip().rstrip(')').lstrip().lstrip('X(').split(',')
    outline = f'{y} {x};'
    outlines.append(outline)

for outline in outlines:
    print(outline)
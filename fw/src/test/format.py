import sys

lines = sys.stdin.read().splitlines()
for line in lines:
    line = line.lstrip().rstrip('\n').rstrip(';')

    if len(line) > 0:
        type, name=line.split()
        out = f'X({name}, {type}) \\'
        print(out)
import sys, struct
g = p = 0
for f in sys.argv[1:]:
    d = open(f, 'rb').read(); i = 0
    while i + 32 <= len(d):
        i += 32; n = 0
        while i + 4 <= len(d) and d[i:i+4] != b'\0\0\0\0':
            i += 4; n += 1
        if i + 4 > len(d): break   # partial game at end
        i += 4; g += 1; p += n
print(g, p)

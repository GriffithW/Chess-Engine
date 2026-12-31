import sys, os
# snap_viri.py DST_DIR SRC... : copy each viri file into DST_DIR, keeping only complete games.
# If SRC is already inside DST_DIR it is trimmed in place.
dst_dir = sys.argv[1]
tot_g = tot_p = 0
for src in sys.argv[2:]:
    d = open(src, 'rb').read()
    i = 0; end = 0; g = p = 0
    while i + 32 <= len(d):
        j = i + 32; n = 0
        while j + 4 <= len(d) and d[j:j+4] != b'\0\0\0\0':
            j += 4; n += 1
        if j + 4 > len(d): break
        i = end = j + 4; g += 1; p += n
    dst = os.path.join(dst_dir, os.path.basename(src))
    with open(dst + '.tmp', 'wb') as f:
        f.write(d[:end])
    os.replace(dst + '.tmp', dst)
    print(f"{os.path.basename(src)}: {g} games {p} positions, dropped {len(d) - end} trailing bytes")
    tot_g += g; tot_p += p
print(f"TOTAL {tot_g} games {tot_p} positions")

# Relabels drawn games that reached K+Q or K+R vs K, drops other "won but drawn" positions.
function flush_game(   i, r) {
    for (i = 1; i <= n; i++) {
        r = (win != "") ? win : res
        if (r == "0.5" && (sc[i] >= 800 || sc[i] <= -800)) { dropped++; continue }
        if (win != "") relabeled++
        print fen[i] " | " sc[i] " | " r
        kept++
    }
    if (win != "") games++
    n = 0; win = ""
}
BEGIN { FS = " \\| " }
NF == 3 {
    split($1, f, " ")
    ply = f[6] * 2 + (f[2] == "b")
    if (ply <= prev || $3 != res) flush_game()
    prev = ply; res = $3
    fen[++n] = $1; sc[n] = $2 + 0
    if (res == "0.5") {
        p = f[1]; gsub(/[^a-zA-Z]/, "", p)
        if (length(p) == 3) {
            if (p ~ /[QR]/ && sc[n] >= 800) win = "1.0"
            if (p ~ /[qr]/ && sc[n] <= -800) win = "0.0"
        }
    }
}
END { flush_game(); print "kept " kept ", relabeled " relabeled " in " games " games, dropped " dropped > "/dev/stderr" }

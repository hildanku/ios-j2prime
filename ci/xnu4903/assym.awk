# Pengganti sed di osfmk/conf/Makefile.template (assym.s): clang baru mencetak nilai 1 karakter sebagai
# ".byte 51" (bukan ".ascii \"3\""), sehingga sed lama tidak mengenalinya. Keluaran sama: "#define N V" dan "#define N_NUM V".
/DEFINITION__define__/ {
	line = $0
	sub(/^[ \t]*DEFINITION__define__/, "", line)
	name = line; sub(/:.*/, "", name)
	rest = line; sub(/^[^:]*:[ \t]*/, "", rest)
	# label dan direktif bisa berada di baris terpisah (sed lama memakai N); lewati .loc/.cfi/komentar di antaranya
	tries = 0
	while (rest !~ /^\.(ascii|byte)/ && tries < 6) { if ((getline nxt) <= 0) break; rest = nxt; sub(/^[ \t]+/, "", rest); tries++ }
	val = ""
	if (rest ~ /^\.ascii/) { v = rest; sub(/^\.ascii[ \t]*"/, "", v); sub(/".*$/, "", v); val = v }
	else if (rest ~ /^\.byte/) { v = rest; sub(/^\.byte[ \t]*/, "", v); n = split(v, a, /[ \t]*,[ \t]*/); for (i = 1; i <= n; i++) val = val sprintf("%c", a[i] + 0) }
	else next
	gsub(/[$#]/, "", val)
	print "#define " name " " val
	print "#define " name "_NUM " val
}

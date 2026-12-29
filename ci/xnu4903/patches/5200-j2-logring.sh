#!/bin/bash
# Dijalankan dalam xnu/. Log konsol 64 KB dulu berhenti saat penuh, sehingga kejadian terakhir hilang (uji HP #29).
# Kini 40 KB pertama tetap (awal boot) dan sisanya melingkar (akhir uji). Byte 0x01 menandai posisi tulis; urutkan dgn scripts/hp/unroll_kmsg.py.
set -euo pipefail
python3 - <<'EOF'
p = 'pexpert/arm/pe_serial.c'
s = open(p).read()
a = '''		mt6737t_rc[2] = n + 1;
	}
}
'''
b = '''		mt6737t_rc[2] = n + 1;
	} else {
		static uint32_t j2_pos = 40960;
		volatile uint8_t *d = (volatile uint8_t *)mt6737t_rc + 12;
		if (j2_pos >= MT6737T_RAMOOPS_SIZE - 12) {
			j2_pos = 40960;
		}
		d[j2_pos++] = (uint8_t)c;
		d[j2_pos >= MT6737T_RAMOOPS_SIZE - 12 ? 40960 : j2_pos] = 1;
	}
}
'''
assert s.count(a) == 1, s.count(a)
open(p, 'w').write(s.replace(a, b))
EOF

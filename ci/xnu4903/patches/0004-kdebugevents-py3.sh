#!/bin/bash
# bsd/kern/makekdebugevents.py adalah Python 2 (#!/usr/bin/python, "print x"); macOS 15 tidak punya python2.
set -e
python3 - <<'PY'
p = 'bsd/kern/makekdebugevents.py'; s = open(p).read()
s = s.expandtabs(8)
s = s.replace('#!/usr/bin/python', '#!/usr/bin/env python3', 1)
s = s.replace("re.compile('0x(", "re.compile(r'0x(")
s = s.replace('print "typedef struct {"', 'print("typedef struct {")').replace('print "        uint32_t   id;"', 'print("        uint32_t   id;")')
s = s.replace('print "        const char *name;"', 'print("        const char *name;")').replace('print "} kd_event_t;"', 'print("} kd_event_t;")')
s = s.replace('print "kd_event_t kd_events[] = {"', 'print("kd_event_t kd_events[] = {")')
s = s.replace('print "        {0x%x, \\"%s\\"}," % mapping', 'print("        {0x%x, \\"%s\\"}," % mapping)').replace('print "};"', 'print("};")')
open(p, 'w').write(s)
PY
python3 -c "import ast,sys; ast.parse(open('bsd/kern/makekdebugevents.py').read())" && echo py3-ok

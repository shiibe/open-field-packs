import math, os

here = os.path.dirname(os.path.abspath(__file__))
A4 = 440 / 88200 * 2 ** 32
edge = [round(A4 * 2 ** ((n - 69.5) / 12)) for n in range(1, 128)]
cents = [round(2 ** (c / 1200) * 2 ** 31) for c in range(1200)]
amp = [round(10 ** (-cb / 200) * 32767) for cb in range(961)]

def rows(xs, per):
    return ',\n'.join('    ' + ', '.join(str(x) for x in xs[i:i + per]) for i in range(0, len(xs), per))

with open(os.path.join(here, 'sf2go_tables.h'), 'w') as f:
    f.write('#pragma once\n// Written by make_tables.py.\n\n')
    f.write('// The step at the lower edge of each note from 1 to 127, half a semitone below it: a step below EDGE[0] is note 0.\n')
    f.write('static const unsigned SG_EDGE[127] = {\n%s};\n\n' % rows(edge, 8))
    f.write('// 2^(c/1200) for c from 0 to 1199, with 2^31 standing for 1.\n')
    f.write('static const unsigned SG_CENTS[1200] = {\n%s};\n\n' % rows(cents, 8))
    f.write('// The gain of an attenuation of 0 to 960 centibels, with 32767 standing for 1.\n')
    f.write('static const unsigned short SG_AMP[961] = {\n%s};\n' % rows(amp, 16))

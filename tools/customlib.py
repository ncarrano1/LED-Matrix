"""Project symbol library: parts drawn the way this design uses them."""
from sexp import parse


def _pin(typ, x, y, ang, name, number):
    return ('(pin %s line (at %s %s %s) (length 2.54) (name "%s" (effects (font (size 1.27 1.27)))) '
            '(number "%s" (effects (font (size 1.27 1.27)))))') % (typ, x, y, ang, name, number)


def _sym(name, prefix, value, desc, rect, pins, ref_at, val_at):
    return '''(symbol "%s" (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)
 (property "Reference" "%s" (at %s %s 0) (effects (font (size 1.27 1.27)) (justify left)))
 (property "Value" "%s" (at %s %s 0) (effects (font (size 1.27 1.27)) (justify left)))
 (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
 (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
 (property "Description" "%s" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
 (symbol "%s_0_1" (rectangle (start %s %s) (end %s %s) (stroke (width 0.254) (type default)) (fill (type background))))
 (symbol "%s_1_1" %s))''' % (name, prefix, ref_at[0], ref_at[1], value, val_at[0], val_at[1], desc,
                             name, rect[0], rect[1], rect[2], rect[3], name, ' '.join(pins))


def symbols():
    out = {}
    # --- SN74AHCT245PW: A side left, B side right, straight through
    pins = []
    for i in range(8):
        y = 10.16 - 2.54 * i
        pins.append(_pin('input', -12.7, y, 0, 'A%d' % (i + 1), str(2 + i)))
        pins.append(_pin('output', 12.7, y, 180, 'B%d' % (i + 1), str(18 - i)))
    pins.append(_pin('input', -12.7, -12.7, 0, 'DIR', '1'))
    pins.append(_pin('input', -12.7, -15.24, 0, '~{OE}', '19'))
    pins.append(_pin('power_in', 0, 17.78, 270, 'VCC', '20'))
    pins.append(_pin('power_in', 0, -20.32, 90, 'GND', '10'))
    out['SN74AHCT245PW'] = _sym('SN74AHCT245PW', 'U', 'SN74AHCT245PW',
                                'Octal bus transceiver, TTL-level inputs, 5 V, TSSOP-20',
                                (-10.16, 15.24, 10.16, -17.78), pins, (-10.16, 16.51), (2.54, 16.51))
    # --- HUB75 2x8 header, pins listed in the order the signals arrive
    order = [('OE', 15), ('LAT', 14), ('CLK', 13), ('R1', 1), ('G1', 2), ('B1', 3), ('R2', 5), ('G2', 6),
             ('B2', 7), ('E', 8), ('A', 9), ('B', 10), ('C', 11), ('D', 12), ('GND', 4), ('GND', 16)]
    pins = [_pin('passive', -7.62, 17.78 - 2.54 * i, 0, n, str(k)) for i, (n, k) in enumerate(order)]
    out['HUB75_2x08'] = _sym('HUB75_2x08', 'J', 'HUB75', 'HUB75 LED panel header, 2x8, 2.54 mm, shrouded',
                             (-5.08, 20.32, 5.08, -22.86), pins, (-5.08, 21.59), (-5.08, -24.13))
    # --- SWD 2x5 1.27 mm, custom pinout matching the owner's programming cable
    rows = [('passive', 'NRST', 1, 7.62), ('passive', 'SWDIO', 4, 5.08), ('passive', 'SWCLK', 2, 2.54),
            ('passive', '3V3', 7, -2.54), ('passive', '3V3', 8, -5.08),
            ('passive', 'GND', 5, -10.16), ('passive', 'GND', 6, -12.7),
            ('no_connect', 'NC', 3, -17.78), ('no_connect', 'NC', 9, -20.32), ('no_connect', 'NC', 10, -22.86)]
    pins = [_pin(t, -7.62, y, 0, n, str(k)) for t, n, k, y in rows]
    out['SWD_2x05'] = _sym('SWD_2x05', 'P', 'SWD', 'SWD header 2x5 1.27 mm, custom pinout',
                           (-5.08, 10.16, 5.08, -25.4), pins, (-5.08, 11.43), (-5.08, -26.67))
    return out


def write_library(path):
    body = '\n'.join(symbols().values())
    open(path, 'w').write('(kicad_symbol_lib (version 20251024) (generator "led_matrix_driver_tools") '
                          '(generator_version "10.0")\n' + body + '\n)\n')


def embedded(lib_nick):
    """Symbols as parsed trees, named for embedding in a schematic."""
    from sexp import Q
    res = {}
    for name, txt in symbols().items():
        t = parse(txt)
        t[1] = Q(lib_nick + ':' + name)
        res[lib_nick + ':' + name] = t
    return res

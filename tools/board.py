# SPDX-License-Identifier: Apache-2.0
"""Illustrated pin map, viewed from the component side with the antenna at the top."""
from pathlib import Path

LEFT = '3V3 3V3 RST 4 5 6 7 15 16 17 18 8 3 46 9 10 11 12 13 14 5V G'.split()
RIGHT = 'G TX RX 1 2 42 41 40 39 38 37 36 35 0 45 48 47 21 20 19 G G'.split()
PINS = {(1,1):('#ff997f','3V3'),(1,4):('#ffc764','CLK'),(1,5):('#82cafe','DAT'),
        (1,6):('#6ae7c6','KEY'),(1,22):('#d3e4e8','GND'),(3,1):('#d3e4e8','GND')}


def board():
    parts=['''<svg xmlns="http://www.w3.org/2000/svg" role="img" aria-labelledby="title" viewBox="0 0 428 553">
<title id="title">ESP32-S3-DevKitC-1 v1.1, antenna up, USB to UART on the left</title>
<defs>
<linearGradient id="steel" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#eef4f3"/><stop offset=".6" stop-color="#b0c6ca"/><stop offset="1" stop-color="#7c969e"/></linearGradient>
<pattern id="grid" width="16" height="16" patternUnits="userSpaceOnUse"><circle cx="4" cy="4" r=".9" fill="#a4c5c8" opacity=".25"/></pattern>
</defs>
<rect width="428" height="553" rx="20" fill="#112e38"/><rect width="428" height="553" rx="20" fill="url(#grid)"/>
<g font-family="IBM Plex Mono, ui-monospace, monospace" text-anchor="middle" font-weight="600">
<rect x="110" y="62" width="216" height="431" rx="13" fill="#081920" opacity=".5"/>
<rect x="106" y="57" width="216" height="430" rx="11" fill="#143f44" stroke="#749395" stroke-width="1.6"/>
<path d="M152 71H278V23H152Z" fill="#1d252a"/>
<path d="M171 68V39H185V54H200V39H215V54H230V39H256V50" fill="none" stroke="#dbb178" stroke-width="4"/>
<rect x="155" y="67" width="118" height="146" fill="url(#steel)" stroke="#d0dcdc" rx="5"/>
<g fill="#25434b"><text x="214" y="110" font-size="17">ESP32-S3</text><text x="214" y="128" font-size="12">WROOM-1</text>
<text x="214" y="163" font-size="13">N16R8</text></g>
<path d="M176 229H265V296H216V338H167M185 253V310H248V413H276M166 344H191V399H157M243 306V243H269" fill="none" stroke="#478586" stroke-width="1.6"/>
<text x="120" y="44" fill="#e2edeb" font-size="13">J1</text><text x="308" y="44" fill="#e2edeb" font-size="13">J3</text>''']
    for col,pins,x,direction in ((1,LEFT,119,-1),(3,RIGHT,309,1)):
        for i,pin in enumerate(pins,1):
            y=73+19*(i-1)
            color,what=PINS.get((col,i),('#a8bdbc',''))
            parts.append(f'<circle cx="{x}" cy="{y}" r="5.7" fill="{color}"/><circle cx="{x}" cy="{y}" r="2.7" fill="#0a242b"/>')
            parts.append(f'<text x="{x-direction*21}" y="{y+3.8}" font-size="10.5" fill="{color}">{pin}</text>')
            if what:
                end=x+direction*26
                parts.append(f'<path d="M{x+direction*6} {y}H{end}" stroke="{color}" stroke-width="1.5"/>')
                parts.append(f'<text x="{end+direction*39}" y="{y+4}" fill="{color}" font-size="12">{what} · {i}</text>')
    for j in range(2):
        for i in range(6):
            x=163+87*j
            y=236+i*12
            parts.append(f'<rect x="{x}" y="{y}" width="13" height="6" rx="1" fill="#aebfc0"/><rect x="{x+3}" y="{y}" width="7" height="6" fill="#353438"/>')
    parts.append('''<rect x="194" y="242" width="38" height="38" rx="3" fill="#12232b" stroke="#6e8383"/>
<rect x="195" y="338" width="38" height="40" fill="#101f26" stroke="#7c958e"/>
<text x="214" y="361" font-size="8" fill="#9cbab9">UART</text>
<rect x="166" y="311" width="17" height="17" rx="2" fill="#e6efee"/><circle cx="174.5" cy="319.5" r="6" fill="#facedd"/>
<text x="202" y="323" font-size="10" fill="#c0dcd6">RGB</text>''')
    for x,title,port,accent in [(177,'BOOT','UART','#6ae7c6'),(251,'RST','USB','#8eaaac')]:
        parts.append(f'''<rect x="{x-14}" y="395" rx="3" width="28" height="22" fill="#8da4a6"/><circle cx="{x}" cy="406" r="9" fill="#1a262a"/>
<text x="{x}" y="434" font-size="10" fill="#cadbd9">{title}</text>
<rect x="{x-23}" y="449" width="46" height="45" rx="5" fill="url(#steel)" stroke="{accent}" stroke-width="3"/>
<path d="M{x-14} 455v20M{x+14} 455v20" stroke="#627d7f" stroke-width="4"/>
<rect x="{x-18}" y="483" width="36" height="8" rx="3" fill="#0c212b"/>
<text x="{x}" y="527" fill="{accent}" font-size="14">{port}</text>''')
    parts.append('''<path d="M57 510H137L153 492" stroke="#6ae7c6" stroke-width="2.4" fill="none"/><circle cx="154" cy="492" r="4" fill="#6ae7c6"/>
<text x="84" y="528" fill="#6ae7c6" font-size="12">USB DATA</text>
<text x="364" y="233" fill="#b7d8d9" font-size="12">v1.1</text>
</g></svg>''')
    return '\n'.join(parts)+'\n'


if __name__=='__main__':
    (Path(__file__).resolve().parents[1]/'docs'/'board.svg').write_text(board(),encoding='utf-8')

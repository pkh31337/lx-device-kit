# SPDX-License-Identifier: Apache-2.0
"""Print-friendly connections. Breadboard rows 2, 4, 8, 10, 12 and 14 are examples."""
from html import escape as esc
from pathlib import Path

sea='#00756a'
ink='#102f49'
blue='#205bbb'
gray='#5b7186'


def rect(x,y,w,h,c,r=0,attr=''):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{c}" {attr}/>'
def text(x,y,s,c='#18364c',size=16,anc='middle',w=700):
    return f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{w}" fill="{c}" text-anchor="{anc}">{esc(s)}</text>'
def circ(x,y,r,c,extra=''):return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}" {extra}/>'
def path(d,c,width=2):return f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round"/>'
def svg(w,h,inner,title):return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" role="img" font-family="Pretendard, IBM Plex Sans KR, Apple SD Gothic Neo, Noto Sans KR, sans-serif" aria-label="{esc(title)}"><title>{esc(title)}</title>{inner}</svg>'


def wires():
    q=rect(0,0,930,625,'#f1f6fa',16)
    q+=text(132,40,'① 개발 보드 핀',ink,18)+text(377,40,'② 빵판 한쪽',ink,18)+text(724,40,'③ 버튼과 마이크',ink,18)
    q+=rect(20,64,218,495,ink,13)+text(129,102,'ESP32-S3', 'white',21)+text(129,127,'DevKitC-1 · v1.1','#accbde',16)
    q+=rect(271,64,250,495,'#fff',10,'stroke="#cad7e2"')
    xs=[334,370,406,442,478]
    yc=lambda n:94+29*n
    for i in range(5):q+=text(xs[i],95,'abcde'[i],gray,17)
    for i in range(1,16):
        y=yc(i)
        q+=text(295,y+5,str(i),gray,14)
        if i in [2,4,8,10,12,14]:
            q+=rect(318,y-11,177,22,'#dff2e9' if i<6 else '#dfedfa',6)
        for x in xs:
            q+=rect(x-5,y-5,10,10,'#97aab6',2)+rect(x-3,y-3,6,6,'#435a68',1)
    def row(n,label,code,c,d,part):
        y=yc(n)
        a=text(39,y+5,label,'#c6dcf0',15,'start')+text(196,y+6,code,'white',17,'end')
        a+=path(f'M222 {y} H334',c,6)+path(f'M341 {y} H469',c,2)
        a+=path(f'M478 {y} H{d}',c,6)
        for x in (222,334,478,d):
            a+=circ(x,y,6,c,'stroke="#ffffff" stroke-width="1.8"')
        a+=rect(279,y-12,32,24,'white',5,f'stroke="{c}" stroke-width="1.4"')+text(295,y+5,str(n),ink,16)
        if part:a+=text(d+17,y+6,part,ink,17,'start')
        return a
    q+='<g class="buttonparts">'
    q+=row(2,'J1-6','6 · 입력','#138478',565,'')+row(4,'J1-22','G','#384c62',565,'')
    q+=rect(555,131,348,118,'#e1f2ee',14)
    q+=path('M554 152 H603 V173 M554 210 H603 V188','#164f50',4)
    q+=text(650,167,'순간 누름 버튼',sea,19,'start')+text(650,197,'e2와 e4가 눌릴 때만 연결',ink,16,'start',500)
    q+=circ(603,173,6,'#005b51')+circ(603,188,6,'#005b51')
    q+=path('M603 188 L583 169','#a1481e',4)
    q+='</g><g class="micparts">'
    q+=rect(555,263,348,292,'#e4edfa',14)+text(729,297,'PDM 마이크 · 4346 + 4209',blue,18)
    for n,label,id,c,name in [
        (8,'J1-1','3V3','#c94236','3V  ·  전원'),
        (10,'J3-1','G','#384c62','GND  ·  공통 접지'),
        (12,'J1-5','5 · 입력','#245dc3','DAT  ·  데이터'),
        (14,'J1-4','4 · 출력','#b27b00','CLK  ·  클록')]:
        q+=row(n,label,id,c,607,name)
    q+=text(729,541,'4핀 케이블 끝의 신호명 기준',blue,15)
    q+='</g>'
    q+=text(465,599,'USB 전원을 빼고 연결하세요. 보드의 실제 핀 위치는 앞면 위치도에서 확인합니다.',ink,17)
    return svg(930,625,q,'개발 보드와 빵판 연결. 버튼은 e2와 e4, 마이크는 e8, e10, e12, e14.')+'\n'


if __name__=='__main__':
    (Path(__file__).resolve().parents[1]/'docs'/'wiring.svg').write_text(wires(),encoding='utf-8')

# SPDX-License-Identifier: Apache-2.0
"""Local, one-phone desktop exercise for Windows x64 and Python 3.12."""
import asyncio
from pathlib import Path
from queue import SimpleQueue
import os
import threading
import sys
import tkinter as tk
from tkinter import filedialog, messagebox

import pc_audio


def capture(cancel):
    import sounddevice as sd
    rate = int(sd.query_devices(kind='input')['default_samplerate'])
    if not 8000 <= rate <= 96000:
        raise ValueError('Mic sample rate')
    raw = bytearray()
    with sd.RawInputStream(channels=1, samplerate=rate, dtype='int16') as stream:
        while len(raw) < 6*rate:
            if cancel.is_set():
                return None
            data, overflow = stream.read(min(rate//25, 3*rate - len(raw)//2))
            if overflow:
                raise OSError('Missing samples')
            raw.extend(data)
    return pc_audio.pcm(bytes(raw), rate, 1)


def radio(events, stop, allow, clip):
    import winrt.runtime as rt
    from windows_ble import peripheral
    from win_store import WindowsIdentity
    async def start():
        identity = WindowsIdentity(Path(os.environ['LOCALAPPDATA']) / 'LX Device Kit' / 'practice')
        def show(device, phone):
            events.put(('pins', (device, phone)))
        async def approve():
            events.put(('approve', None))
            while not allow.is_set():
                await asyncio.sleep(.05)
            return not stop.is_set()
        def ready():
            events.put(('ready', identity.pinned() is not None))
        task = asyncio.create_task(peripheral(identity, 'LX PC', show, approve, clip=clip, ready=ready))
        try:
            while not stop.is_set() and not task.done():
                await asyncio.sleep(.05)
            if task.done():
                await task
        finally:
            if not task.done():
                task.cancel()
                await asyncio.gather(task, return_exceptions=True)
    rt.init_apartment(rt.ApartmentType.MULTI_THREADED)
    try:
        asyncio.run(start())
    finally:
        rt.uninit_apartment()


class Desktop:
    def __init__(self, root, en):
        self.root, self.en, self.running, self.clip = root, en, False, None
        self.closing = False
        t = self.t
        root.title('λx   ·   Device Kit')
        root.configure(bg='#111114', padx=22, pady=17)
        root.protocol('WM_DELETE_WINDOW', self.close)
        def text(line, size=11, color='#dddde4'):
            w = tk.Label(root, text=line, bg='#111114', fg=color, font=('Segoe UI', size),
                         wraplength=545, justify='left', anchor='w')
            w.pack(fill='x', pady=4)
            return w
        def button(title, command, blue=False):
            b = tk.Button(root, text=title, command=command, relief='flat', bd=0,
                          font=('Segoe UI', 11), bg='#1664d9' if blue else '#292930',
                          fg='white', activebackground='#354765', activeforeground='white', pady=6)
            b.pack(fill='x', pady=4)
            return b
        text(t('이 PC를 λx에 연결', 'Connect this PC to λx'), 18, 'white')
        text(t('폰 한 대에 선택한 소리 한 건만 공개합니다. 읽기 전용입니다.',
               'One phone can read just the clip you choose.'))
        self.pick = [button(t('10초 시험음', '10-second sample'), lambda: self.set_clip(None)),
                     button(t('WAV 파일 선택', 'Choose a WAV file'), self.file),
                     button(t('내 목소리 3초 녹음', 'Record my voice for 3 seconds'), self.record)]
        self.pick.append(button(t('연속 녹음과 실시간 AI · 새 창', 'Continuous recording and live AI'),
                                self.voice))
        self.selected = text('', 11, '#80bdff')
        self.start = button(t('폰에서 찾을 수 있게 열기', 'Make visible to phone'), self.share, True)
        self.state = text(t('휴대폰에서 λx를 열어 주세요.', 'Open λx on your phone.'))
        self.ids = text('', 10, 'white')
        self.ids.configure(font=('Consolas', 10), wraplength=610)
        self.accept = button(t('두 지문 모두 일치 · 승인', 'Both fingerprints match · Approve'), self.confirm)
        self.cancel = button(t('중단하고 소리 지우기', 'Stop and clear clip'), self.stop)
        self.reset = button(t('이 PC의 폰 등록 해제', 'Forget phone on this PC'), self.forget)
        self.done()
        self.root.after(50, self.tick)

    def t(self, ko, en):
        return en if self.en else ko

    def close(self):
        self.closing = True
        self.stop()
        if not self.running:
            self.root.destroy()

    def stop(self):
        if self.running:
            self.cancelled.set()
            self.accept.config(state='disabled')
        self.set_clip(None)

    def confirm(self):
        if self.running and not self.cancelled.is_set():
            self.allowed.set()
        self.accept.config(state='disabled')

    def done(self):
        self.running = False
        self.ids.config(text='')
        for w in self.pick + [self.start, self.reset]:
            w.config(state='normal')
        self.accept.config(state='disabled')
        self.set_clip(None)
        if self.closing:
            self.root.destroy()

    def set_clip(self, data):
        self.clip = data
        self.selected.config(text=(self.t('선택한 소리', 'Selected') + '   ·   ' +
            (self.t('시험음 10초', 'Sample, 10 s') if data is None else
             'WAV   %.2f s' % ((len(data)-44)/32000))))

    def voice(self):
        import subprocess
        if not self.running:
            subprocess.Popen([sys.executable, '-B', str(Path(__file__).with_name('voice.py')), 'pc'],
                             creationflags=subprocess.CREATE_NEW_CONSOLE)

    def file(self):
        path = filedialog.askopenfilename(filetypes=[('PCM WAV','*.wav')])
        if path:
            try:
                self.set_clip(pc_audio.load(Path(path)))
                self.state.config(text=self.t('폰에 보낼 소리를 확인하세요.', 'Check your selection before sharing.'))
            except Exception:
                self.set_clip(None)
                messagebox.showerror('WAV', self.t('10초 이내의 16비트 PCM WAV를 선택하세요.',
                                                    'Choose a 16-bit PCM WAV up to 10 seconds.'))

    def record(self):
        if messagebox.askokcancel('λx', self.t('주변 사람의 동의를 확인하세요. 지금 마이크를 3초간 켭니다.',
                                                'Get consent first. Turn on the microphone for 3 seconds now?')):
            self.begin(True)

    def share(self):
        self.begin(False)

    def forget(self):
        if not messagebox.askyesno('λx', self.t('이 PC에서만 등록을 지울까요? 폰에서도 이 PC를 따로 해제하세요.',
                                                'Forget on this PC? Remove the PC on your phone separately.')):
            return
        from win_store import WindowsIdentity
        try:
            identity = WindowsIdentity(Path(os.environ['LOCALAPPDATA']) / 'LX Device Kit' / 'practice')
            identity.forget(identity.pinned())
            self.state.config(text=self.t('등록한 폰 없음', 'No phone paired'))
        except Exception:
            self.state.config(text=self.t('등록 정보를 확인하세요.', 'Check local registration storage.'))

    def begin(self, recording):
        if self.running:
            return
        self.running = True
        self.events, self.cancelled, self.allowed = SimpleQueue(), threading.Event(), threading.Event()
        for w in self.pick + [self.start, self.reset]:
            w.config(state='disabled')
        self.state.config(text=self.t('● 마이크 녹음 중 · 3초', '● Recording · 3 seconds') if recording
                          else self.t('블루투스 확인 중', 'Checking Bluetooth'),
                          fg='#ff7979' if recording else 'white')
        clip = self.clip
        def work():
            try:
                if recording:
                    data = capture(self.cancelled)
                    self.events.put(('recorded', data))
                else:
                    radio(self.events, self.cancelled, self.allowed, clip)
                    self.events.put(('end', None))
            except Exception as e:
                self.events.put(('error', type(e).__name__))
        threading.Thread(target=work, daemon=True).start()

    def tick(self):
        t = self.t
        while self.running and not self.events.empty():
            action, value = self.events.get()
            if action in ('end','recorded','error'):
                cancelled = self.cancelled.is_set()
                self.done()
                if self.closing:
                    return
                msg = t('연결 종료 · 다시 열 수 있습니다.', 'Ended. Open again to reconnect.')
                if cancelled:
                    msg = t('중단했습니다.', 'Stopped.')
                elif action == 'recorded':
                    self.set_clip(value)
                    msg = t('녹음 완료 · 공개하려면 위의 파란 버튼을 누르세요.', 'Recorded. Use the blue button to share.')
                elif action == 'error':
                    msg = {
                        'NotImplementedError': t('주변 기기 역할을 지원하는 블루투스가 필요합니다.', 'Bluetooth peripheral mode required.'),
                        'TimeoutError': t('시간이 지났습니다. 다시 시작하세요.', 'Timed out. Try again.'),
                        'PortAudioError': t('마이크와 Windows 권한을 확인하세요.', 'Check microphone and permission.'),
                    }.get(value, t('연결 또는 권한을 확인하세요. ', 'Check connection or permissions. ')+value)
                self.state.config(text=msg, fg='white')
            elif not self.cancelled.is_set():
                if action == 'ready':
                    self.state.config(text=t('등록된 폰에서 다시 연결하세요.', 'Reconnect on the paired phone.') if value
                                      else t('90초 안에 λx → 기기 → 기기 등록', 'Within 90 seconds open λx → Devices → Add device'))
                elif action == 'pins':
                    self.state.config(text=t('폰에서 기기와 폰 지문을 모두 비교하고 먼저 승인하세요.',
                                              'Compare both IDs in the app. Approve on the phone first.'))
                    def fmt(data):
                        return '\n'.join(' '.join(data[j:j+8].upper() for j in range(i,i+32,8)) for i in (0,32))
                    self.ids.config(text='DEVICE\n'+fmt(value[0])+'\nPHONE\n'+fmt(value[1]))
                elif action == 'approve':
                    self.accept.config(state='normal')
                    self.state.config(text=t('둘 다 일치할 때만 50초 안에 승인하세요.', 'Approve within 50 s only if both match.'))
        self.root.after(50, self.tick)


if __name__ == '__main__':
    if sys.platform != 'win32' or sys.version_info[:2] != (3, 12):
        raise SystemExit('Use Python 3.12 on Windows. See docs/START.md.')
    window = tk.Tk()
    ui = Desktop(window, '--en' in sys.argv)
    window.mainloop()

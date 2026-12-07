"""ORBI USB companion for Windows. Local Ollama inference, opt-in activity expressions."""
import asyncio
import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import queue
import re
import textwrap
import threading
import time
import tkinter as tk
from tkinter import ttk
import unicodedata
from urllib.error import HTTPError
from urllib.request import Request, urlopen

MODES = ("Auto", "Music", "AI", "Coding", "Study", "Gaming", "Off")
MUSIC_APPS = ("applemusic", "spotify", "music.ui", "tidal", "foobar2000", "amazonmusic", "musicbee", "itunes")
def classify(exe, title, music):
    exe, title = exe.casefold(), title.casefold()
    if music: return 1
    if any(x in title for x in ("chatgpt", "claude", "perplexity", "google gemini", "microsoft copilot")) or exe in ("chatgpt.exe","claude.exe"):
        return 2
    if exe in ("code.exe","devenv.exe","arduino ide.exe","arduino.exe","pycharm64.exe","idea64.exe","windowsterminal.exe"):
        return 3
    if exe in ("winword.exe","powerpnt.exe","acrord32.exe","onenote.exe","sumatrapdf.exe") or any(x in title for x in ("google docs", "khan academy", "google classroom")):
        return 4
    if any(x in exe for x in ("minecraft","robloxplayer","rocketleague","forzahorizon")) or "minecraft" in title:
        return 5
    return 0

def foreground():
    user, kernel=ctypes.windll.user32, ctypes.windll.kernel32
    user.GetForegroundWindow.restype=wintypes.HWND
    hwnd=user.GetForegroundWindow()
    if not hwnd: return "", ""
    buf=ctypes.create_unicode_buffer(512)
    user.GetWindowTextW(wintypes.HWND(hwnd),buf,len(buf))
    pid=wintypes.DWORD()
    user.GetWindowThreadProcessId(wintypes.HWND(hwnd),ctypes.byref(pid))
    kernel.OpenProcess.restype=wintypes.HANDLE
    handle=kernel.OpenProcess(0x1000,False,pid.value)
    exe=""
    if handle:
        try:
            path=ctypes.create_unicode_buffer(1024); length=wintypes.DWORD(len(path))
            if kernel.QueryFullProcessImageNameW(wintypes.HANDLE(handle),0,path,ctypes.byref(length)):
                exe=Path(path.value).name
        finally: kernel.CloseHandle(wintypes.HANDLE(handle))
    return exe,buf.value

async def watch_music(state, enabled, stop):
    from winrt.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
    from winrt.windows.media.control import GlobalSystemMediaTransportControlsSessionPlaybackStatus as Status
    from winrt.windows.media import MediaPlaybackType
    manager=await Manager.request_async()
    while not stop.is_set():
        music=False
        if enabled.is_set():
            try:
                for sess in manager.get_sessions():
                    info=sess.get_playback_info()
                    if info.playback_status != Status.PLAYING: continue
                    app=sess.source_app_user_model_id.casefold()
                    if info.playback_type==MediaPlaybackType.MUSIC or any(x in app for x in MUSIC_APPS):
                        music=True; break
                    if "chrome" in app or "msedge" in app or "firefox" in app:
                        props=await sess.try_get_media_properties_async()
                        if props.playback_type==MediaPlaybackType.MUSIC or props.album_title:
                            music=True; break
            except (OSError,RuntimeError): pass
        state["music"]=music
        await asyncio.sleep(1)

def oled_pages(text):
    # The built-in OLED font supports ASCII. Convert the response for the physical OLED.
    text=text.translate(str.maketrans({"’":"'","“":'"',"”":'"',"–":"-","—":"-","×":"x","÷":"/","°":" deg ","π":"pi","→":"->","²":"^2"}))
    text=unicodedata.normalize("NFKD",text).encode("ascii","replace").decode()
    rows=[]
    for line in text.splitlines():
        rows.extend(textwrap.wrap(line.expandtabs(),21) or [""])
    if not rows: rows=["(empty answer)"]
    return ["".join(row.ljust(21) for row in (rows[i:i+4]+[""]*3)[:4])
            for i in range(0,len(rows),4)][:999]

def frame(pages,index):
    return f"A{index:03}/{len(pages):03}"+pages[index-1]

def ask_model(question,model,history):
    instruction=("You are ORBI, a helpful desk companion for a student. Answer directly in plain text, "
                 "usually 2 to 5 short sentences. Use English or Roman Hindi for the small ASCII OLED. "
                 "If unsure say so. You cannot see the desktop or control apps.")
    messages=[{"role":"system","content":instruction}]+history[-8:]+[{"role":"user","content":question}]
    data=json.dumps({"model":model,"messages":messages,"stream":False,"options":{"num_predict":384}}).encode()
    req=Request("http://127.0.0.1:11434/api/chat",data=data,headers={"Content-Type":"application/json"})
    try:
        with urlopen(req,timeout=180) as res: result=json.load(res)
    except HTTPError as e:
        if e.code==404: raise RuntimeError(f"Model unavailable. Run: ollama pull {model}") from e
        raise
    reply=result["message"]["content"].strip()
    if not reply: raise ValueError("Model returned an empty response.")
    return reply

class App:
    def __init__(self,root):
        import serial
        from serial.tools import list_ports
        self.serial,self.list_ports=serial,list_ports
        self.root=root; root.title("ORBI | Control Center"); root.geometry("940x620"); root.minsize(760,540)
        bg="#0b101a"; panel="#151e2c"; fg="#e2e8f0"; accent="#67e8f9"
        root.configure(bg=bg)
        style=ttk.Style(root); style.theme_use("clam")
        style.configure(".",background=panel,foreground=fg,font=("Segoe UI",11))
        style.configure("TButton",padding=8,background="#243449",foreground=fg)
        style.map("TButton",background=[("active","#37536a")])
        style.configure("TEntry",fieldbackground="#202b3b",foreground=fg,insertcolor=fg)
        style.configure("TCombobox",fieldbackground="#202b3b",foreground=fg,selectbackground="#202b3b",selectforeground=fg)
        style.map("TCombobox",fieldbackground=[("readonly","#202b3b")],foreground=[("readonly",fg)])
        outer=tk.Frame(root,bg=bg,padx=26,pady=24);outer.pack(fill="both",expand=True)
        tk.Label(outer,text="O R B I",font=("Segoe UI",25,"bold"),bg=bg,fg=accent).pack(anchor="w")
        tk.Label(outer,text="CONTROL CENTER  /  DEVICE LINK",bg=bg,fg="#94a3b8").pack(anchor="w",pady=(0,18))
        bar=ttk.Frame(outer,padding=14);bar.pack(fill="x")
        self.port=ttk.Combobox(bar,width=11,state="readonly");self.port.pack(side="left")
        ttk.Button(bar,text="Refresh",command=self.ports).pack(side="left",padx=6)
        self.connect_btn=ttk.Button(bar,text="Connect",command=self.connect);self.connect_btn.pack(side="left")
        self.status=tk.StringVar(value="Select the XIAO port.");tk.Label(outer,textvariable=self.status,bg=bg,fg=accent).pack(anchor="w",pady=8)
        controls=ttk.Frame(outer,padding=14);controls.pack(fill="x",pady=5)
        ttk.Label(controls,text="Activity sync").pack(side="left")
        self.mode=ttk.Combobox(controls,values=MODES,width=10,state="readonly");self.mode.set("Off");self.mode.pack(side="left",padx=8)
        ttk.Label(controls,text="Local AI model").pack(side="left",padx=(16,0))
        self.model=ttk.Entry(controls,width=20);self.model.insert(0,"gemma3:1b");self.model.pack(side="left",padx=8)
        card=ttk.Frame(outer,padding=22);card.pack(fill="both",expand=True,pady=10)
        ttk.Label(card,text="Ask ORBI",font=("Segoe UI",22,"bold")).pack(anchor="w")
        ttk.Label(card,text="Answers appear exclusively on your physical OLED.").pack(anchor="w",pady=(4,20))
        self.q=ttk.Entry(card,font=("Segoe UI",13));self.q.pack(fill="x");self.q.bind("<Return>",lambda _:self.ask())
        actions=ttk.Frame(card);actions.pack(fill="x",pady=14)
        self.ask_btn=ttk.Button(actions,text="Send to ORBI",command=self.ask);self.ask_btn.pack(side="left")
        ttk.Button(actions,text="Replay answer",command=lambda:self.show(1)).pack(side="left",padx=8)
        ttk.Button(actions,text="Return to face",command=lambda:self.send("FACE")).pack(side="left")
        self.note=tk.StringVar(value="Enable Auto to sync foreground application and music activity.")
        ttk.Label(card,textvariable=self.note,wraplength=650).pack(anchor="w",pady=8)
        tk.Label(outer,text="LOCAL AI   /   USB SERIAL   /   OLED-ONLY ANSWERS",bg=bg,fg="#94a3b8").pack(anchor="w")
        self.link=None;self.ready=False;self.pages=[];self.history=[];self.busy=False;self.wire=b""
        self.events=queue.Queue();self.enabled=threading.Event();self.stop=threading.Event()
        self.media={"music":False};self.last_mode=0;self.media_started=False
        self.ports();root.protocol("WM_DELETE_WINDOW",self.close);root.after(80,self.tick)
    def ports(self):
        ports=[x.device for x in self.list_ports.comports()]
        self.port["values"]=ports
        if self.port.get() not in ports:self.port.set(ports[0] if ports else "")
    def drop(self,msg):
        if self.link:self.link.close()
        self.link=None;self.ready=False;self.enabled.clear();self.wire=b""
        self.status.set(msg);self.connect_btn.config(text="Connect")
    def connect(self):
        if self.link:self.drop("Disconnected.");return
        try:
            self.link=self.serial.Serial(self.port.get(),115200,timeout=0,write_timeout=.4)
            self.start=time.monotonic();self.ping=0;self.connect_btn.config(text="Disconnect")
            self.status.set("Looking for ORBI v12...")
        except (OSError,ValueError) as e:self.drop(str(e))
    def send(self,msg):
        if not self.ready:return
        try:self.link.write((msg+"\n").encode("ascii"))
        except (OSError,ValueError) as e:self.drop(str(e))
    def show(self,i):
        if not self.pages:return
        if not self.ready:self.note.set("Connect ORBI, then click Replay answer.");return
        if 1<=i<=len(self.pages):self.send(frame(self.pages,i))
    def ask(self):
        q=self.q.get().strip();model=self.model.get().strip()
        if not q or not model or self.busy:return
        if not self.ready:self.note.set("Connect ORBI before asking a question.");return
        self.busy=True;self.ask_btn.config(state="disabled");self.note.set("Thinking on your laptop...")
        history=self.history.copy()
        def work():
            try:self.events.put(("reply",q,ask_model(q,model,history)))
            except Exception as e:self.events.put(("error",q,str(e)))
        threading.Thread(target=work,daemon=True).start()
    def start_media(self):
        self.media_started=True
        def work():
            try:asyncio.run(watch_music(self.media,self.enabled,self.stop))
            except Exception as e:self.events.put(("media","",str(e)))
        threading.Thread(target=work,daemon=True).start()
    def tick(self):
        now=time.monotonic()
        while not self.events.empty():
            kind,q,value=self.events.get()
            if kind=="media":self.note.set("Windows media detection unavailable. Use manual Music mode.");continue
            self.busy=False;self.ask_btn.config(state="normal")
            if kind=="error":self.note.set("AI request failed. Check Ollama and the selected model.");continue
            self.history.extend([{"role":"user","content":q},{"role":"assistant","content":value}]);self.history=self.history[-8:]

            self.pages=oled_pages(value);self.note.set(f"{len(self.pages)} OLED page(s). Tap next, double-tap previous, hold to exit.")
            self.show(1)
        if self.link:
            try:
                if not self.ready and now-self.ping>.6:
                    self.link.write(b"ORBI?\n");self.ping=now
                self.wire+=self.link.read(self.link.in_waiting)
                while b"\n" in self.wire:
                    line,self.wire=self.wire.split(b"\n",1);line=line.rstrip(b"\r")
                    if line==b"ORBI12 READY":
                        self.ready=True;self.status.set("ORBI connected via "+self.port.get())
                    elif self.ready and re.fullmatch(rb"PAGE [0-9]{1,3}",line):self.show(int(line[5:]))
                if len(self.wire)>2048:self.wire=b""
                if not self.ready and now-self.start>8:self.drop("No v12 response. Check firmware, COM port and USB CDC.")
            except (OSError,ValueError) as e:self.drop(str(e))
        if self.ready and now-self.last_mode>=1:
            mode=self.mode.get()
            if mode=="Auto":
                self.enabled.set()
                if not self.media_started:self.start_media()
                try:mode_id=classify(*foreground(),self.media["music"])
                except OSError:mode_id=0
                if self.busy:mode_id=2
            else:
                self.enabled.clear();mode_id=0 if mode=="Off" else MODES.index(mode)
            self.send("M"+str(mode_id));self.last_mode=now
            if self.ready:self.status.set(f"{self.port.get()} connected   |   Face: "+(MODES[mode_id] if mode_id else "ORBI default"))
        self.root.after(80,self.tick)
    def close(self):
        self.send("M0");self.stop.set();self.drop("Closed.");self.root.destroy()

if __name__=="__main__":
    root=tk.Tk();App(root);root.mainloop()

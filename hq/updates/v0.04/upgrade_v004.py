"""Apply v0.04 to the v0.03 Live Display & Video HQ source folder. Run once."""
from pathlib import Path
import json
root=Path(__file__).resolve().parent

def change(s,a,b):
    if a not in s: raise RuntimeError('Unexpected v0.03 source: '+a[:90])
    return s.replace(a,b)

backend=root/'backend.py'; app=root/'src/App.tsx'
s=backend.read_text(encoding='utf-8'); t=app.read_text(encoding='utf-8')
if 'ORBI22 STATS' in s: raise SystemExit('v0.04 already applied')
s=change(s,'from ctypes import wintypes','from ctypes import wintypes\nfrom laptop_telemetry import sample, stats_packet')
s=change(s,'self.last_seen=0','self.last_seen=0;self.stats_cap=False')
s=change(s,'    def log(self,msg):','    stats_enabled=False\n    stats=None\n    stats_at=0\n    stats_sent=0\n    def log(self,msg):')
s=change(s,"elif self.ready and self.sync and re.fullmatch(rb'SCREEN [0-7]", "elif self.ready and self.sync and line==b'ORBI22 STATS':\n            self.stats_cap=True\n        elif self.ready and self.sync and re.fullmatch(rb'SCREEN [0-8]")
s=change(s,'(0,1,2,3,4,5,7)','(0,1,2,3,4,5,7,8)')
s=change(s,'self.sync=False;self.video_cap=False;self.video_active=False','self.sync=False;self.stats_cap=False;self.video_cap=False;self.video_active=False')
s=change(s,'    def video_start(self):', '''    def enable_stats(self,enabled):
        if not isinstance(enabled,bool):raise RuntimeError('Invalid telemetry setting')
        self.stats_enabled=enabled;self.stats=None;self.stats_at=0;self.stats_sent=0
        if not enabled and self.ready and self.stats_cap:self.send('STOFF')
    def open_stats(self):
        if not self.stats_enabled or not self.ready or not self.stats_cap:raise RuntimeError('Enable telemetry and connect OS 2.2')
        if self.busy or self.pending or self.video_active or self.screen==6:raise RuntimeError('Exit the current activity first')
        if self.stats is not None:self.send(stats_packet(self.stats))
        self.send('STATS')
    def set_emotion(self,value):
        if type(value) is not int or not 0<=value<15:raise RuntimeError('Invalid emotion')
        if not self.ready or not self.stats_cap:raise RuntimeError('Connect OS 2.2 first')
        if self.busy or self.pending or self.video_active or self.screen==6:raise RuntimeError('Exit the current activity first')
        self.mode='Off';self.activity=0;self.send('E '+str(value))
    def video_start(self):''')
s=change(s,"self.send('M'+str(2 if self.busy else self.activity));self.last=now", "self.send('M'+str(2 if self.busy else self.activity));self.last=now\n                        if self.ready and self.stats_cap and self.stats_enabled and self.stats is not None and now-self.stats_at<6 and now-self.stats_sent>=2:\n                            self.send(stats_packet(self.stats));self.stats_sent=now")
s=change(s,'return dict(sync=self.sync,','return dict(statsCap=self.stats_cap,statsEnabled=self.stats_enabled,stats=self.stats if self.stats_enabled and time.monotonic()-self.stats_at<6 else None,sync=self.sync,')
s=change(s,'B=Bridge()','''B=Bridge()
def stats_worker():
    while not B.stop:
        if B.stats_enabled:
            data=sample()
            with B.lock:
                if B.stats_enabled:B.stats=data;B.stats_at=time.monotonic()
        time.sleep(2)
''')
s=change(s,"elif p=='/api/video/start':", "elif p=='/api/stats/enable':B.enable_stats(d['enabled'])\n                    elif p=='/api/stats/open':B.open_stats()\n                    elif p=='/api/emotion':B.set_emotion(d['id'])\n                    elif p=='/api/video/start':")
s=change(s,'threading.Thread(target=B.tick,daemon=True).start();','threading.Thread(target=stats_worker,daemon=True).start();threading.Thread(target=B.tick,daemon=True).start();')
t=change(t,'type State={','type State={statsCap:boolean;statsEnabled:boolean;stats:Stats|null;')
t=change(t,'const initial:State={','type Stats={cpu:number|null;ram:number|null;gpu:number|null;battery:number|null;charging:boolean|null;down:number|null;up:number|null};\nconst initial:State={statsCap:false,statsEnabled:false,stats:null,')
t=change(t,"'PRIVATE ANSWER','VIDEO'","'PRIVATE ANSWER','VIDEO','LAPTOP STATUS'")
t=change(t,'ORBI / OS 2.1 HQ','ORBI / UPDATE v0.04')
t=change(t,"s.videoCap?'OS 2.1 / Media sync'","s.statsCap?'OS 2.2 / Emotion + stats':s.videoCap?'OS 2.1 / Media sync'")
t=change(t,'<Card title="FIRMWARE-DEPENDENT CONTROLS"', '''<Card title="EMOTION ENGINE 2" sub="15 firmware moods, spring gaze and transition animation. Live view shows the actual OLED."><div className="row wrap">{['Neutral','Happy','Surprised','Sleepy','Angry','Sad','Excited','Love','Curious','Shy','Winking','Starstruck','Cool','Laughing','Nervous'].map((m,i)=><button key={m} disabled={!connected||!s.statsCap||s.busy||s.pending||s.videoActive||s.screen===6} onClick={()=>act('emotion',{id:i})}>{m}</button>)}<button disabled={!connected||!s.statsCap} onClick={()=>act('mode',{mode:'Auto'})}>Restore Auto</button></div><LiveFace state={s}/></Card><Card title="FIRMWARE-DEPENDENT CONTROLS"''')
t=change(t,'{page===\'Device Monitor\'&&<><Card title="USB CONNECTION">','''{page==='Device Monitor'&&<><Card title="LIVE LAPTOP TELEMETRY" sub="Opt-in local sampling every two seconds. No data is uploaded."><div className="row wrap"><button className={s.statsEnabled?'':'primary'} onClick={()=>act('stats/enable',{enabled:!s.statsEnabled})}>{s.statsEnabled?'Disable telemetry':'Enable telemetry'}</button><button disabled={!s.statsEnabled||!connected||!s.statsCap||s.busy||s.pending||s.videoActive||s.screen===6} onClick={()=>act('stats/open')}>Show on ORBI</button></div><div className="grid two">{(['cpu','ram','gpu','battery'] as const).map(k=>{const n=s.stats?.[k];return <div key={k} className="card"><div className="card-title">{k.toUpperCase()}</div><strong>{n==null?'Unavailable':n+'%'}</strong><progress max={100} value={n??0} style={{width:'100%',accentColor:'#00e5ff'}}/>{k==='battery'&&s.stats?.charging!=null&&<p>{s.stats.charging?'Charging':'On battery'}</p>}</div>})}</div><p className="muted">Network ↓ {s.stats?.down??'—'} KB/s · ↑ {s.stats?.up??'—'} KB/s. GPU: NVIDIA driver utility if available. OS 2.2 is required for the OLED stats screen.</p></Card><Card title="USB CONNECTION">''')
backend.write_text(s,encoding='utf-8');app.write_text(t,encoding='utf-8')
p=root/'package.json';o=json.loads(p.read_text());o['version']='0.4.0';p.write_text(json.dumps(o,indent=2)+'\n')
p=root/'requirements.txt';p.write_text(p.read_text().rstrip()+'\npsutil>=5.9,<8\n')
p=root/'Download_Firmware.cmd';p.write_text(p.read_text().replace('ORBI_Single_21','ORBI_Single_22').replace('771834d0aa06643d9cb71acbe303a7aaed9b9616','30647516adb8f20b4c41d2f2f711de8da87d4ec9'))
print('ORBI HQ v0.04 applied')

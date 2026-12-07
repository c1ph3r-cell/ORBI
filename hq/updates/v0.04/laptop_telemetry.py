"""Opt-in local laptop telemetry; no network requests or account data."""
import subprocess, time
try:
    import psutil
except ImportError:
    psutil=None
_previous=None

def percent(x):
    try:return max(0,min(100,round(float(x))))
    except (TypeError,ValueError,OverflowError):return None

def sample():
    global _previous
    out=dict(cpu=None,ram=None,gpu=None,battery=None,charging=None,down=None,up=None)
    if psutil:
        try:
            out['cpu']=percent(psutil.cpu_percent(interval=.15));out['ram']=percent(psutil.virtual_memory().percent)
            battery=psutil.sensors_battery()
            if battery is not None:out['battery']=percent(battery.percent);out['charging']=battery.power_plugged
            counters=psutil.net_io_counters();now=time.monotonic()
            if counters and _previous:
                t,r,w=_previous;dt=now-t
                if dt>0:out['down']=round(max(0,counters.bytes_recv-r)/dt/1024,1);out['up']=round(max(0,counters.bytes_sent-w)/dt/1024,1)
            if counters:_previous=(now,counters.bytes_recv,counters.bytes_sent)
        except Exception:pass
    try:
        r=subprocess.run(['nvidia-smi','--query-gpu=utilization.gpu','--format=csv,noheader,nounits'],capture_output=True,text=True,timeout=2,check=True,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        out['gpu']=percent(r.stdout.splitlines()[0])
    except (OSError,subprocess.SubprocessError,IndexError):pass
    return out

def stats_packet(data):
    vals=[percent(data.get(k)) for k in ('cpu','ram','gpu','battery')]
    vals=[-1 if x is None else x for x in vals]
    charging=data.get('charging');vals.append(int(charging) if isinstance(charging,bool) else -1)
    return 'T '+' '.join(map(str,vals))

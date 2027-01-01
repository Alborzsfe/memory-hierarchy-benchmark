"""Reproducible, sequential benchmark orchestration and CSV/SVG report."""
import argparse, csv, io, json, os, platform, statistics, subprocess, time
from pathlib import Path

def capture(cmd):
    p=subprocess.run(cmd,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    return p.stdout.strip(),p.returncode

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--out',default='results')
    ap.add_argument('--sizes',default='4,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768,65536')
    ap.add_argument('--repeats',type=int,default=5)
    ap.add_argument('--steps',type=int,default=2_000_000)
    ap.add_argument('--target-mib',type=int,default=128)
    ap.add_argument('--stride',type=int,default=64)
    ap.add_argument('--pressure-mib',type=int,default=64,help='size of each worker array (two allocated); zero disables')
    ap.add_argument('--pressure-sizes',default='1024,16384,65536')
    a=ap.parse_args()
    out=Path(a.out);out.mkdir(parents=True,exist_ok=True)
    cpu_model=next((l.split(':',1)[1].strip() for l in Path('/proc/cpuinfo').read_text().splitlines() if l.startswith('model name')), 'unknown')
    meta={'date_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'platform':platform.platform(),'cpu_model':cpu_model,'cpu_count':os.cpu_count(),'allowed_cpus':sorted(os.sched_getaffinity(0)),'compiler':capture(['cc','--version'])[0],'config':vars(a),'cache_listing':capture(['lscpu','-C'])[0],'environment':'shared cloud VM/container; CPU scheduling may vary'}
    for f in ['/sys/fs/cgroup/cpu.max','/sys/fs/cgroup/memory.max','/proc/meminfo']:
        p=Path(f)
        if p.exists():meta[f]=p.read_text().splitlines()[:3]
    out.joinpath('environment.json').write_text(json.dumps(meta,indent=2))
    sizes=[int(i) for i in a.sizes.split(',')]
    rows=[]
    def bench(*args):
        cmd=['./memprobe',*map(str,args)]
        result=subprocess.run(cmd,check=True,text=True,capture_output=True)
        rows.extend(csv.DictReader(io.StringIO(result.stdout)))
    test=subprocess.run(['./memprobe','selftest'],check=True,text=True,capture_output=True)
    out.joinpath('selftest.txt').write_text(test.stdout)
    for n in sizes:
        bench('latency',n,a.repeats,a.steps,a.stride)
        bench('copy',n,a.repeats,a.target_mib)
    if a.pressure_mib:
        for n in map(int,a.pressure_sizes.split(',')):
            if n not in sizes:bench('latency',n,a.repeats,a.steps,a.stride)
            bench('latency',n,a.repeats,a.steps,a.stride,a.pressure_mib)
    with out.joinpath('raw.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
    groups={}
    for r in rows:groups.setdefault((r['mode'],int(r['size_bytes']),int(r['stride_bytes']),int(r['pressure_mib'])),[]).append(r)
    summary=[]
    for (mode,n,stride,p),rr in sorted(groups.items()):
        vals=[float(r['value']) for r in rr]
        summary.append(dict(mode=mode,size_bytes=n,stride_bytes=stride,pressure_mib=p,repeats=len(vals),units='ns/load' if mode=='latency' else 'GB/s (logical read+write)',median=statistics.median(vals),minimum=min(vals),maximum=max(vals),mean=statistics.mean(vals),stdev=statistics.stdev(vals) if len(vals)>1 else 0,background_median_GBps=statistics.median(float(r['background_GBps']) for r in rr)))
    with out.joinpath('summary.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(summary[0]));w.writeheader();w.writerows(summary)
    # matplotlib optional; data and testing never require it.
    try:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
        fig,axes=plt.subplots(1,2,figsize=(11,4.4))
        for ax,mode,ylabel in zip(axes,['latency','copy'],['Dependent access (ns/load)','Logical copy throughput (GB/s)']):
            for p in sorted(set(r['pressure_mib'] for r in summary if r['mode']==mode)):
                group=[r for r in summary if r['mode']==mode and r['pressure_mib']==p]
                x=[r['size_bytes']/1024 for r in group];y=[r['median'] for r in group]
                err=[[r['median']-r['minimum'] for r in group],[r['maximum']-r['median'] for r in group]]
                ax.errorbar(x,y,yerr=err,marker='o',capsize=3,label=f'{p} MiB worker array' if p else 'No worker')
            ax.set_xscale('log',base=2);ax.set_xlabel('One array / chase span (KiB)');ax.set_ylabel(ylabel);ax.grid(alpha=.25);ax.legend(fontsize=8)
        fig.suptitle('Memory hierarchy microbenchmarks: median and full observed range')
        fig.tight_layout();fig.savefig(out/'memory_hierarchy.png',dpi=150);plt.close(fig)
    except ImportError:
        print('matplotlib not available: CSV files created; plot skipped.')
    print(f'{len(rows)} measurements, {len(summary)} configurations saved to {out}')
if __name__=='__main__':main()

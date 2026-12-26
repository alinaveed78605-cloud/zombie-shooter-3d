import json,sys,os,subprocess,urllib.request,concurrent.futures as cf
out=sys.argv[1]
def get(u): return subprocess.run(['curl','-sSLf','--retry','3','-A','Mozilla/5.0',u],capture_output=True).stdout
J=[]
for n in sys.argv[2].split(','):
    try: d=json.loads(get('https://api.polyhaven.com/files/'+n))['gltf']['1k']['gltf']
    except Exception as e: print('no',n,e); continue
    J.append((d['url'],f'{out}/{n}/{n}.gltf')); J+=[(v['url'],f'{out}/{n}/{k}') for k,v in d['include'].items() if '..' not in k]
def g(q):
    os.makedirs(os.path.dirname(q[1]),exist_ok=True); return subprocess.run(['curl','-sSLf','--retry','3','-A','Mozilla/5.0','-o',q[1],q[0]],capture_output=True).returncode
with cf.ThreadPoolExecutor(6) as e: print(len(J),'files, bad',sum(1 for r in e.map(g,J) if r))

import json,sys,subprocess,concurrent.futures as cf
def get(u): return subprocess.run(['curl','-sSLf','--retry','3','-A','Mozilla/5.0',u],capture_output=True).stdout
def g(n):
    d=json.loads(get('https://api.polyhaven.com/files/'+n)); u=d['tonemapped']['url']; r=subprocess.run(['curl','-sSLf','--retry','3','-A','Mozilla/5.0','-o',sys.argv[1]+'/'+n+'.jpg',u],capture_output=True); return n,u,r.returncode
with cf.ThreadPoolExecutor(6) as e: print(*e.map(g,sys.argv[2].split(',')),sep='\n')

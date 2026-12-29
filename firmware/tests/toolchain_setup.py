import json,os,subprocess,sys
D='/tmp/tc/data/packages/esp32'
os.makedirs('/tmp/tc/dl',exist_ok=True)
def get(url,sha,dest):
    f='/tmp/tc/dl/'+url.split('/')[-1]
    if not os.path.exists(f): subprocess.check_call(['curl','-sSL','--retry','3','-o',f,url])
    import hashlib
    assert 'SHA-256:'+hashlib.sha256(open(f,'rb').read()).hexdigest()==sha,f
    if os.path.exists(dest): return
    t=dest+'.x'; os.makedirs(t)
    subprocess.check_call(['unzip','-q',f,'-d',t] if f.endswith('zip') else ['tar','xf',f,'-C',t])
    e=os.listdir(t); os.rename(t+'/'+e[0] if len(e)==1 else t,dest)
for v in sys.argv[1:]:
    p=json.load(open(f'/tmp/tc/idx-{v}.json'))['packages'][0]; pl=p['platforms'][0]
    os.makedirs(D+'/hardware/esp32',exist_ok=True); os.makedirs(D+'/tools',exist_ok=True)
    get(pl['url'],pl['checksum'],D+'/hardware/esp32/'+v)
    need={t['name']:t['version'] for t in pl['toolsDependencies'] if t['name'] in('esp-x32','esptool_py','esp32-libs')}
    for t in p['tools']:
        if need.get(t['name'])==t['version']:
            for s in t['systems']:
                if s['host']=='x86_64-pc-linux-gnu':
                    os.makedirs(D+'/tools/'+t['name'],exist_ok=True); get(s['url'],s['checksum'],D+f"/tools/{t['name']}/{t['version']}"); print(t['name'],t['version'],'ok')

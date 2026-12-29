import sys; sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from emosync_body import *
P=make(); D=dummies()
A=dict(P); 
for n in('stem','ball'):
    m=A.pop(n)
    for s in(-1,1): A[n+str(s)]=antenna_xf(m.rotate([0,0,0 if s==1 else 180]),s)
al={**A,**D}; k=list(al)
print('static overlaps mm3 >0.5:')
for i in range(len(k)):
    for j in range(i+1,len(k)):
        v=(al[k[i]]^al[k[j]]).volume()
        if v>.5: print(' ',k[i],k[j],round(v,1),np.round((al[k[i]]^al[k[j]]).bounding_box(),1))
ins={k:al[k] for k in('chassis','base','devkit','battery','charger','boost','switch','buzzer')}
sh={k:al[k] for k in('head','body','oled','touch','led','heart','ear_button','button_plug','tact')}
print('slide-in:')
from collections import defaultdict
w=defaultdict(list)
for d in range(0,86,2):
    for a,m in ins.items():
        for b,n in sh.items():
            r=m.translate([0,0,-d])^n
            if r.volume()>.3: w[a,b].append((r.volume(),d,np.round(r.bounding_box(),1).tolist()))
for k_,v in w.items(): print(' ',k_,len(v),max(v))
allm=union(list(A.values())); print('overall',np.round(allm.bounding_box(),1))

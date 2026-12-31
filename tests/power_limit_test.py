#!/usr/bin/env python3
# The decisions of /usr/local/lib/dynos/power-limit against a simple model of a Mac that is held back above some power.
import pathlib
import importlib.machinery, importlib.util
l=importlib.machinery.SourceFileLoader("pl",str(pathlib.Path(__file__).resolve().parent.parent/"profile/airootfs/usr/local/lib/dynos/power-limit")); s=importlib.util.spec_from_loader("pl",l); m=importlib.util.module_from_spec(s); s.loader.exec_module(m)
def sim(real,rest=13,want=36,vary=False,secs=120,online=True,need=3,lag=.4,hot0=0):
    b=m.Budget(); lim=100; over=0; hold=hot0; trips=0; supply=rest+5
    for i in range(int(secs/.5)):
        p=5.5 if hold>0 else min(want if not vary or i//9%2 else 4,lim); supply+=((rest+p)-supply)*lag
        over=over+1 if supply>real else 0
        if hold>0: hold-=1
        elif over>=need: hold=6; trips+=1; over=0
        lim=b.step(supply,p,hold>0)
    return trips,round(lim,1),b.ceiling
for r in (30,45,61,96): print(r,sim(r))
print('vary',sim(30,vary=True)); assert sim(30,vary=True)[0]<=2;
b=sim(30); assert b[0]<=2 and 14<=b[1]<=17, b
assert sim(61)[0]==0 and sim(61)[1]==28
x=m.Budget(); x.step(40,28,False); x.step(40,28,True); assert x.ceiling==28.5; x.replug(); assert x.ceiling==85
for need in (1,2,3,16):
  for lag in (.2,.4,.8):
    for hot0 in (0,6):
      for vary in (False,True):
        r=sim(30,need=need,lag=lag,hot0=hot0,vary=vary); assert r[0]<=3 and r[1]>=13, (need,lag,hot0,vary,r)
print("ok")

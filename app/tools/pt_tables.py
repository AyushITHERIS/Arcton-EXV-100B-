"""Print generated development tables. Run from the controller root."""
import sys, struct, zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'build-app-checks/thermo'))
import CoolProp.CoolProp as cp
assert cp.get_global_param_string('version')=='7.2.0'
print('/* Generated with CoolProp 7.2.0 HEOS via app/tools/pt_tables.py. Development only. */')
print('static const refrigerant_profile_t library[]={')
for fluid in ('R134a','R32','R410A','R407C','R404A','R507A','R1234ze(E)'):
    sides=[]
    worst=0
    for quality in (1,0):
        points=[]
        for t in range(-40,41,2):
            p=cp.PropsSI('P','T',273.15+t,'Q',quality,fluid)/1e5
            points.append((round(p,7),t))
        sides.append(points)
        for (a,t),(b,_) in zip(points,points[1:]):
            for step in range(1,10):
                temp=t+step/5
                p=cp.PropsSI('P','T',273.15+temp,'Q',quality,fluid)/1e5
                worst=max(worst,abs(t+2*(p-a)/(b-a)-temp))
    print(fluid,round(worst,5),file=sys.stderr)
    assert worst<0.1
    raw=b''.join(struct.pack('<ff',p,t) for points in sides for p,t in points)
    print('{.id=%d,.version=1,.point_count=41,.crc=0x%08xU,.name="%s",'%
          (('R134a','R32','R410A','R407C','R404A','R507A','R1234ze(E)').index(fluid)+1001,zlib.crc32(raw),fluid))
    for name,points in zip(('dew','bubble'),sides):
        print('.'+name+'={'+','.join('{%.7fF,%d}'%(p,t) for p,t in points)+'},')
    print('},')
print('};')

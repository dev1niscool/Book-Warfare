"""Trace the photographed Cowperthwaite-to-court entrance in the rendered and collision sections."""
import argparse
import math
import struct
import zlib
from pathlib import Path

DEFAULT=Path(__file__).resolve().parents[1]/'Content/Campus/Survey.bwm'
length=math.hypot(35.16,12.59); tx,tz=35.16/length,12.59/length


def local(p):
    x,z,h=(n/100 for n in p)
    return ((x-124.79)*tx+(z-248.76)*tz, (z-248.76)*tx-(x-124.79)*tz, h)


def meshes(path):
    raw=zlib.decompress(path.read_bytes()[8:])
    nc,nt,_,_=struct.unpack_from('<4I',raw); offset=16+nc*4
    visible=[]; collision=[]
    for _ in range(nt):
        x,z,ng=struct.unpack_from('<iiI',raw,offset); offset+=12
        for _ in range(ng):
            mat,nv,ni=struct.unpack_from('<III',raw,offset); offset+=12
            vertices=offset; indices=vertices+nv*16; offset=indices+ni*4
            if (x,z)!=(0,1): continue
            pts=[local(struct.unpack_from('<3i',raw,vertices+16*i)) for i in range(nv)]
            out=collision if mat==255 else visible
            for a,b,c in struct.iter_unpack('<3I',memoryview(raw)[indices:offset]):
                p=pts[a],pts[b],pts[c]
                if all(v[2]>6.0 for v in p): continue
                if min(v[0] for v in p)>33 or max(v[0] for v in p)<12: continue
                if min(v[1] for v in p)>51 or max(v[1] for v in p)<-6: continue
                out.append(p)
    return visible,collision


def sub(a,b): return [i-j for i,j in zip(a,b)]
def dot(a,b): return sum(i*j for i,j in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])


def segment(mesh,start,end):
    direction=sub(end,start); result=math.inf
    for a,b,c in mesh:
        e1,e2=sub(b,a),sub(c,a)
        p=cross(direction,e2); det=dot(e1,p)
        if abs(det)<1e-8:continue
        offset=sub(start,a); u=dot(offset,p)/det
        if u<0 or u>1:continue
        q=cross(offset,e1);v=dot(direction,q)/det
        if v<0 or u+v>1:continue
        t=dot(e2,q)/det
        if 0<=t<=1: result=min(result,t)
    return result*math.sqrt(dot(direction,direction))


def check(path=DEFAULT):
    visual,physical=meshes(path)
    for mesh in (visual,physical):
        # A standing UE capsule has clearance at its centre and at both shoulders.
        for u in (21.12,21.55,21.98):
            for h in (.45,1.64):
                assert math.isinf(segment(mesh,(u,-5.8,h),(u,20,h))), ('obstructed street-to-court lane',u,h)
        for u,d in [(19.87,.48),(22.70,4.50),(22.70,7.15),(19.85,11.15)]:
            distance=segment(mesh,(21.55,d,1.5),(u,d,1.5))
            assert .15<distance<abs(u-21.55), ('missing support',u,d,distance)
        cover=segment(mesh,(21.55,6.1,1.5),(21.55,6.1,6))
        assert abs(cover+1.5-5.34)<.15,('missing concrete soffit',cover)
        for d in (1,6,10):
            floor=segment(mesh,(21.55,d,.45),(21.55,d,-.05))
            assert abs(.45-floor-.033)<.035,('missing passage floor',d,floor)
    print('Verified standing-width Cowperthwaite passage, four piers, paved floor and soffit in native render and collision geometry.')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('survey',nargs='?',type=Path,default=DEFAULT)
    check(parser.parse_args().survey)

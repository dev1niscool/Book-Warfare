"""Author seamless metric-scale native material maps. No downloaded artwork is used."""
from pathlib import Path
import numpy as np
from PIL import Image

DEST=Path(__file__).resolve().parents[1]/'Art/CampusSurfaces/Maps'
SIZE=256


def make_maps():
    DEST.mkdir(parents=True,exist_ok=True)
    rng=np.random.default_rng(51924)
    y,x=np.mgrid[0:SIZE,0:SIZE]/SIZE
    def noise(cells):
        field=rng.normal(0,1,(cells,cells))
        iy,ix=(y*cells).astype(int),(x*cells).astype(int)
        fy,fx=y*cells-iy,x*cells-ix
        fy=fy*fy*(3-2*fy);fx=fx*fx*(3-2*fx)
        return (1-fy)*((1-fx)*field[iy,ix]+fx*field[iy,(ix+1)%cells])+fy*((1-fx)*field[(iy+1)%cells,ix]+fx*field[(iy+1)%cells,(ix+1)%cells])
    soft=noise(12); pores=noise(64); grain=rng.normal(0,1,(SIZE,SIZE))
    def save(name,albedo,height,rough,metal,ao,strength):
        def byte(a): return np.uint8(np.clip(a,0,1)*255+.5)
        def field(a): return np.broadcast_to(a,x.shape)
        def rgb(*channels): return np.stack([field(a) for a in channels],axis=-1)
        xgrad=(np.roll(height,-1,axis=1)-np.roll(height,1,axis=1))*.5*strength
        ygrad=(np.roll(height,-1,axis=0)-np.roll(height,1,axis=0))*.5*strength
        n=rgb(-xgrad,ygrad,1)
        n/=np.linalg.norm(n,axis=-1,keepdims=True)
        Image.fromarray(byte(rgb(albedo,albedo,albedo))).save(DEST/f'T_{name}_Base.png',optimize=True)
        Image.fromarray(byte(n*.5+.5)).save(DEST/f'T_{name}_Normal.png',optimize=True)
        Image.fromarray(byte(rgb(rough,metal,ao))).save(DEST/f'T_{name}_RMA.png',optimize=True)
    def joint(v):
        edge=np.minimum(v%1,1-v%1)
        return np.clip((.057-edge)*29,0,1)
    # The native brick UV repeat is 0.96 m: four stretchers per course and twelve courses.
    course=np.floor(y*12).astype(int); bx=x*4+(course%2)*.5
    mortar=np.maximum(joint(y*12),joint(bx))
    blocks=rng.uniform(-.04,.04,(12,4))[course,np.floor(bx).astype(int)%4]
    save('Brick',.95+blocks+.011*grain-.15*mortar,1-mortar+.062*pores,.81+.09*mortar+.026*pores,0,1-.13*mortar,1.28)
    joints=np.maximum(joint(y*3),joint(x*2+(np.floor(y*3)%2)*.5))
    save('Stone',.96+.021*soft+.017*pores-.09*joints,.18*pores-.52*joints,.78+.045*pores,0,1-.075*joints,.67)
    boards=np.clip((.038-np.minimum((y*8)%1,1-(y*8)%1))*31,0,1)
    lumber=np.sin(y*2*np.pi*48+.7*soft+.3*pores)
    save('Board',.956+.018*soft+.010*lumber-.095*boards,.09*lumber+.055*pores-.67*boards,.83+.034*pores,0,1-.085*boards,.83)
    granules=np.clip(.38*grain+.20*pores,-1,1)
    save('Aggregate',.934+.063*granules+.022*soft,.21*granules,.88+.055*granules,0,.98+.018*granules,.8)
    seam=np.maximum(joint(y*8),joint(x*4+np.floor(y*8)%2*.5))
    save('Slate',.94+.035*soft-.10*seam,.07*pores-.9*seam,.62+.10*pores,0,1-.075*seam,1.13)
    blades=np.sin(y*2*np.pi*66+.8*pores+3*soft)
    save('Lawn',.934+.047*soft+.035*blades+.022*grain,.18*blades+.09*pores,.92+.035*pores,0,.98+.016*blades,1.18)
    save('Asphalt',.944+.027*soft+.025*grain,.1*grain+.042*pores,.91+.042*pores,0,.984+.012*pores,.75)
    save('Paving',.966+.018*soft+.009*pores-.08*joints,.046*pores-.7*joints,.83+.035*pores,0,1-.065*joints,.8)
    ripples=np.sin(2*np.pi*(7*x+4*y)+.8*soft)+.48*np.sin(2*np.pi*(17*x-9*y)+.8*soft)
    save('Water',.985+.008*ripples,.7*ripples,.19+.025*ripples,.02,1,1.05)
    flat=np.zeros_like(x)
    save('Neutral',1,flat,1,0,1,0)
if __name__=='__main__': make_maps()

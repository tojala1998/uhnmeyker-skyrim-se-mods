# The 3BA body the pieces are fitted to: its shape, its sliders, and the body presets (BodySlide .xml files)
import glob,xml.etree.ElementTree as ET
import numpy as np
from nif import osd,se

class Body:
    def __init__(s,bodyslide):
        a=bodyslide+'ShapeData/SE 3BBB Amazing/'; s.nif=a+'SE 3BBB Body Amazing v2.nif'
        s.D=osd(a+'SE 3BBB Body Amazing v2.osd'); b=se(s.nif)['3BA']; s.V0=b['V'].astype(float); s.T=b['T'].astype(int); s.skin=b['skin']
        s.sliders=[(x.get('name'),float(x.get('small') or 0),float(x.get('big') or 0),x.get('invert')=='true',[d.text.split('\\')[1] for d in x if d.get('target')=='3BA'])
            for q in ET.parse(bodyslide+'SliderSets/SE 3BBB Amazing.osp').getroot().iter('SliderSet') if q.get('name')=='CBBE 3BBB Body Amazing' for x in q.findall('Slider')]
        s.presets={p.get('name'):{(q.get('name'),q.get('size')[0]):float(q.get('value')) for q in p.iter('SetSlider')} for f in sorted(glob.glob(bodyslide+'SliderPresets/*.xml')) for p in ET.parse(f).getroot().iter('Preset')}
    def shape(s,preset,w):          # w: 0 = thin end of the weight slider, 1 = heavy end
        V=s.V0.copy()
        for n,sm,b,inv,ds in s.sliders:
            v=s.presets[preset].get((n,'b' if w else 's'),b if w else sm)/100
            if inv: v=1-v
            if v:
                for d in ds: V[s.D[d]['i']]+=s.D[d]['d']*v
        return V

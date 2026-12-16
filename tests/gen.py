import math, struct, zipfile, sys, os
out = sys.argv[1]
def torus(R=30, r=10, nu=64, nv=32):
    P = lambda u,v: ((R+r*math.cos(v))*math.cos(u), (R+r*math.cos(v))*math.sin(u), r*math.sin(v))
    V=[];T=[]
    for i in range(nu):
        for j in range(nv):
            V.append(P(2*math.pi*i/nu, 2*math.pi*j/nv))
    for i in range(nu):
        for j in range(nv):
            a=i*nv+j; b=((i+1)%nu)*nv+j; c=((i+1)%nu)*nv+(j+1)%nv; d=i*nv+(j+1)%nv
            T.append((a,b,c)); T.append((a,c,d))
    return V,T
V,T = torus()
def cross(a,b,c):
    e1=[b[k]-a[k] for k in range(3)]; e2=[c[k]-a[k] for k in range(3)]
    n=[e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]]
    l=math.sqrt(sum(x*x for x in n)) or 1
    return [x/l for x in n]
with open(out+'/torus_bin.stl','wb') as f:
    f.write(b'binary stl'.ljust(80,b' ')); f.write(struct.pack('<I',len(T)))
    for t in T:
        a,b,c=V[t[0]],V[t[1]],V[t[2]]
        f.write(struct.pack('<12fH',*cross(a,b,c),*a,*b,*c,0))
with open(out+'/cube_ascii.stl','w') as f:
    f.write('solid cube\n')
    cv=[(0,0,0),(10,0,0),(10,10,0),(0,10,0),(0,0,10),(10,0,10),(10,10,10),(0,10,10)]
    faces=[(0,3,2),(0,2,1),(4,5,6),(4,6,7),(0,1,5),(0,5,4),(1,2,6),(1,6,5),(2,3,7),(2,7,6),(3,0,4),(3,4,7)]
    for t in faces:
        n=cross(*[cv[i] for i in t]); f.write(' facet normal %g %g %g\n  outer loop\n'%tuple(n))
        for i in t: f.write('   vertex %g %g %g\n'%cv[i])
        f.write('  endloop\n endfacet\n')
    f.write('endsolid cube\n')
def mesh(V,T):
    return '<mesh><vertices>'+''.join('<vertex x="%f" y="%f" z="%f"/>'%v for v in V)+'</vertices><triangles>'+''.join('<triangle v1="%d" v2="%d" v3="%d"/>'%t for t in T)+'</triangles></mesh>'
xml = '''<?xml version="1.0" encoding="UTF-8"?>
<model unit="millimeter" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">
<resources>
<object id="1" type="model">%s</object>
<object id="2" type="model"><components><component objectid="1" transform="1 0 0 0 1 0 0 0 1 0 0 0"/><component objectid="1" transform="0.5 0 0 0 0.5 0 0 0 0.5 70 0 0"/></components></object>
</resources>
<build><item objectid="2" transform="1 0 0 0 1 0 0 0 1 0 0 0"/><item objectid="1" transform="0 1 0 -1 0 0 0 0 1 0 -80 0"/></build>
</model>'''%mesh(V,T)
with zipfile.ZipFile(out+'/two_tori.3mf','w',zipfile.ZIP_DEFLATED) as z:
    z.writestr('[Content_Types].xml','<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"/>')
    z.writestr('3D/3dmodel.model',xml)
print(len(T),'tris')

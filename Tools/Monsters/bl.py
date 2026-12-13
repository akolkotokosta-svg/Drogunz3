import bpy,numpy as np,sys
from mathutils import Vector
D=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/mon/"
names=sys.argv[sys.argv.index('--')+1:] or ['Ripper','Skitter','Watcher','Juggernaut','Stalker','Warden']
COL={'Ripper':(1,.03,.02),'Skitter':(1,.7,.03),'Watcher':(1,.05,.8),'Juggernaut':(1,.3,.02),'Stalker':(.5,.1,1),'Warden':(1,.06,.01)}
for n in names:
    bpy.ops.wm.read_factory_settings(use_empty=True); d=np.load(D+n+'.npz')
    m=bpy.data.meshes.new('SK_'+n); m.from_pydata((d['V']*.01).tolist(),[],d['F'].tolist()); m.update()
    li=np.empty(len(m.loops),int); m.loops.foreach_get('vertex_index',li)
    for un,k in (('UV0','U0'),('UV1','U1')):
        l=m.uv_layers.new(name=un); l.data.foreach_set('uv',d[k][li].astype('f4').ravel())
    m.polygons.foreach_set('use_smooth',[True]*len(m.polygons)); mat=bpy.data.materials.new('Flesh'); m.materials.append(mat)
    o=bpy.data.objects.new('SK_'+n,m); s=bpy.context.scene; s.collection.objects.link(o)
    bn=[str(b) for b in d['bn']]; vg=[o.vertex_groups.new(name=b) for b in bn]; wi,ww=d['wi'],d['ww']
    for k in range(4):
        for b in range(len(bn)):
            sel=np.where((wi[:,k]==b)&(ww[:,k]>0))[0]
            q=np.round(ww[sel,k]*40).astype(int)
            for v in np.unique(q):
                if v: vg[b].add(sel[q==v].tolist(),v/40.,'REPLACE')
    bpy.context.view_layer.objects.active=o; o.select_set(True); mod=o.modifiers.new('d','DECIMATE'); mod.ratio=min(1,float(d['tris'])/len(d['F'])); bpy.ops.object.modifier_apply(modifier='d')
    a=bpy.data.armatures.new('A'); ao=bpy.data.objects.new('Armature',a); s.collection.objects.link(ao); bpy.context.view_layer.objects.active=ao; bpy.ops.object.mode_set(mode='EDIT')
    for b,p,h in zip(bn,d['bp'],d['bh']):
        e=a.edit_bones.new(b); e.head=Vector(h)*.01; e.tail=e.head+Vector((0,0,.08)); e.roll=0
        if str(p): e.parent=a.edit_bones[str(p)]
    bpy.ops.object.mode_set(mode='OBJECT'); o.parent=ao; am=o.modifiers.new('a','ARMATURE'); am.object=ao
    for q in bpy.data.objects: q.select_set(True)
    bpy.ops.export_scene.fbx(filepath=D+f'SK_{n}.fbx',use_selection=True,object_types={'ARMATURE','MESH'},bake_anim=False,add_leaf_bones=False,mesh_smooth_type='OFF',axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',primary_bone_axis='Y',secondary_bone_axis='X')
    mat.use_nodes=True; nt=mat.node_tree; b=nt.nodes['Principled BSDF']; uv=nt.nodes.new('ShaderNodeUVMap'); uv.uv_map='UV0'; sp=nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(uv.outputs[0],sp.inputs[0])
    mx=nt.nodes.new('ShaderNodeMix'); mx.data_type='RGBA'; nt.links.new(sp.outputs[0],mx.inputs[0]); mx.inputs[6].default_value=(.22,.02,.018,1) if n!='Stalker' else (.5,.46,.44,1); mx.inputs[7].default_value=(.62,.55,.44,1); nt.links.new(mx.outputs[2],b.inputs['Base Color'])
    b.inputs['Roughness'].default_value=.38; b.inputs['Emission Color'].default_value=COL[n]+(1,); mu=nt.nodes.new('ShaderNodeMath'); mu.operation='MULTIPLY'; mu.inputs[1].default_value=3; nt.links.new(sp.outputs[1],mu.inputs[0]); nt.links.new(mu.outputs[0],b.inputs['Emission Strength'])
    w=bpy.data.worlds.new('w'); s.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.03,.03,.035,1)
    c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); s.collection.objects.link(c); s.camera=c; h=float(d['V'][:,2].max())*.01
    for p,e in (((3,-3,4),450),((-3,2,4),300),((2,3,2),150)):
        l=bpy.data.objects.new('l',bpy.data.lights.new('l','POINT')); l.data.energy=e*(h/1.7); l.location=p; s.collection.objects.link(l)
    s.render.engine='CYCLES'; s.cycles.samples=24; s.render.resolution_x=640; s.render.resolution_y=560; sc=max(h,1.5)
    for i,loc in enumerate(((2.6,-1.5,1.4),(-1.7,-.6,2.9))):
        c.location=Vector(loc)*sc*.95; c.rotation_euler=(Vector((0,0,h*.45))-c.location).to_track_quat('-Z','Y').to_euler(); s.render.filepath=D+f'p_{n}_{i}.png'; bpy.ops.render.render(write_still=True)

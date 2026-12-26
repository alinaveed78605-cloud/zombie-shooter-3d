import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy
a=sys.argv[sys.argv.index('--')+1:]; f,out,start,step,count,scale=a[0],a[1],int(a[2]),int(a[3]),int(a[4]),int(a[5])
s=bpy.context.scene; s.sequence_editor_create(); st=s.sequence_editor.strips.new_movie('m',f,1,1,fit_method='ORIGINAL'); e=st.elements[0]; print('INFO',e.orig_width,e.orig_height,st.frame_duration,e.orig_fps)
s.render.resolution_x,s.render.resolution_y=e.orig_width,e.orig_height; s.render.resolution_percentage=scale; s.view_settings.view_transform='Standard'; s.sequencer_colorspace_settings.name='sRGB'; s.render.image_settings.file_format='PNG'; s.render.image_settings.color_mode='RGB'; s.render.use_sequencer=True; s.frame_end=st.frame_duration
for i in range(count):
    n=start+i*step
    if n>st.frame_duration: break
    s.frame_set(n); s.render.filepath=f'{out}_{i:03d}.png'; bpy.ops.render.render(write_still=True)
print('DONE')

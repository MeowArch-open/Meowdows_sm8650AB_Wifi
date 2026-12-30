import json,sys,pathlib
root=pathlib.Path(sys.argv[1]).resolve()/'Include'
dirs=[root/'10.0.26100.0'/d for d in ('km','shared','km/crt','um','ucrt')]+[root/'wdf/kmdf/1.15']
print(json.dumps({'version':0,'case-sensitive':False,'roots':[dict(type='directory',name=str(d),contents=[{'type':'file','name':p.name,'external-contents':str(p)} for p in d.iterdir() if p.is_file()]) for d in dirs]}))

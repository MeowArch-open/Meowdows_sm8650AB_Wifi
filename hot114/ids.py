"""Use the same SDK IDL as the ABI declarations. No guessed vtable indexes."""
import re,sys,uuid
from pathlib import Path
w=Path(sys.argv[1])/'winrt'
spec='\n'.join((w/('windows.networking.'+i+'.idl')).read_text() for i in ('connectivity','networkoperators'))
for n,tag in [('INetworkInformationStatics','Network'),('INetworkOperatorTetheringManagerStatics2','Factory'),('INetworkOperatorTetheringManager2','Manager2'),('INetworkOperatorTetheringSessionAccessPointConfiguration','Session'),('IAsyncInfo','Async')]:
    if n=='IAsyncInfo':
        s=re.search(r'MIDL_INTERFACE\("([\da-fA-F-]+)"\)\s+IAsyncInfo\s*:',(w/'asyncinfo.h').read_text()).group(1)
    else:
        s=re.search(r'\[uuid\(([\da-fA-F-]+)\)\]\s+interface '+n+r'\s*:',spec).group(1)
    a,b,c,*rest=s.split('-')
    print('static const IID id%s={0x%s,0x%s,0x%s,{%s}};'%(tag,a,b,c,','.join(hex(b) for b in uuid.UUID(s).bytes[8:])))

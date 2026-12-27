"""The MPC has six page buttons. Groups a built plugin's pages onto them: pressing a button again shows its next sub-page.
Usage: subpages.py <plugin folder>   (reads <plugin folder>/pages6.json: a list of six lists of page names)"""
import sys,json,glob
P=sys.argv[1]; G=json.load(open(P+'/pages6.json')); D,=glob.glob(P+'/build/Husky*/Plugin Skins'); t=json.load(open(D+'/TUI.json')); q=json.load(open(D+'/Q-Links.json')); tabs=t['pageData']['tabs']; M=q['Screen Mode Q-Links']['map']
pos={n:(k,s) for k,g in enumerate(G) for s,n in enumerate(g)}; assert len(G)<=6 and max(map(len,G))<=8 and sorted(pos)==sorted(x['tabName'] for x in tabs) and len(M)==len(tabs)
if any((x['fnKeyIndex'],x['fnKeySubIndex'])!=pos[x['tabName']] for x in tabs):
    old={(x['fnKeyIndex']+1,x['fnKeySubIndex']+1):pos[x['tabName']] for x in tabs}; assert len(old)==len(tabs)
    for x in tabs: x['fnKeyIndex'],x['fnKeySubIndex']=pos[x['tabName']]
    for m in M: m['Tab'],m['SubTab']=[v+1 for v in old[m['Tab'],m['SubTab']]]
    tabs.sort(key=lambda x:(x['fnKeyIndex'],x['fnKeySubIndex'])); M.sort(key=lambda m:(m['Tab'],m['SubTab'])); json.dump(t,open(D+'/TUI.json','w'),indent=1); json.dump(q,open(D+'/Q-Links.json','w'),indent=1)
print(P.split('/')[-1],'|',' | '.join(' > '.join(g) for g in G))

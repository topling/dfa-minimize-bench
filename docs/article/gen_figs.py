#!/usr/bin/env python3
"""Generate the figures for zhihu-dfa-minimize.md."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle
from matplotlib.ticker import FixedLocator, FixedFormatter
import os

plt.rcParams["font.sans-serif"] = ["Noto Sans CJK SC"]
plt.rcParams["axes.unicode_minus"] = False

INK = "#1F2937"
GRID = "#E5E7EB"
C = dict(graph="#2F6DB3", louds="#7FB3E8", vm="#123E6B",
         fst="#D9822B", hs="#3A9A5B", lf="#8A8F98", java="#9B3D8F", brics="#3A9A5B",
         foma="#8C5A2B", mata="#4E8C3A", autlib="#7A4E9E")

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)))


def save(fig, name):
    path = os.path.join(OUT, os.path.splitext(name)[0] + ".svg")
    fig.savefig(path, format="svg", facecolor="white")
    plt.close(fig)
    print("wrote", path)


def fig_real():
    pts=[(86825,5,171,1194),(135612,856,10366,11163),(318510,36,858,3853),
         (458345,34,1386,56164),(1903294,204,9746,418260),(19530829,3849,135398,None)]
    fig,ax=plt.subplots(figsize=(6.8,6.2),dpi=100)
    for idx,(lab,col,mark) in enumerate([("topling adfa",C["graph"],"o"),("OpenFST",C["fst"],"s"),
                                         ("libfsm",C["lf"],"^")]):
        xs=[p[0] for p in pts if p[1+idx] is not None]
        ys=[p[1+idx] for p in pts if p[1+idx] is not None]
        ax.plot(xs,ys,mark,color=col,markersize=2.5,label=lab,linestyle="none")
    java=[(86825,6008.6),(135612,37377.8),(318510,10282.6),(458345,160533.5),(1903294,181863.1)]
    ax.plot([p[0] for p in java],[p[1] for p in java],"+",color=C["java"],markersize=2.5,label="Lucene",linestyle="none")
    brics=[(86825,30779.6)]
    ax.plot([p[0] for p in brics],[p[1] for p in brics],"x",color=C["brics"],markersize=2.5,label="brics",linestyle="none")
    extra=[("foma",[(86825,19),(135612,2694),(318510,190),(458345,318),(1903294,1839),(19530829,23896)],C["foma"],"+"),
           ("MATA",[(86825,91),(135612,12331),(318510,591),(458345,900),(1903294,3997),(19530829,45475)],C["mata"],"s"),
           ("AutomataLib",[(86825,504),(135612,2225),(318510,471),(458345,3264),(1903294,9649)],C["autlib"],"D"),
           ("Hyperscan32",[(86825,2248),(135612,35627),(318510,3208),(458345,17285),(1903294,420031)],"#B03A2E","v")]
    for lab,pts,col,mark in extra:
        ax.plot([p[0] for p in pts],[p[1] for p in pts],mark,color=col,markersize=2.5,label=lab,linestyle="none")
    for ln in ax.lines:
        if ln.get_marker() == "+":
            ln.set_markeredgewidth(0.7); ln.set_markersize(ln.get_markersize()*2.0)
        elif ln.get_marker() == "x":
            ln.set_markeredgewidth(0.7); ln.set_markersize(ln.get_markersize()*1.5)
    # regex DFA: OpenFST and libfsm land within 3% on the y axis; draw libfsm hollow on top
    ax.plot([135612],[11163],"^",markersize=4,markerfacecolor="none",markeredgecolor=C["lf"],markeredgewidth=1.8,linestyle="none",zorder=6)
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlim(1.5e3,3e7); ax.set_ylim(0.2,10**6.5)
    ax.xaxis.set_major_locator(FixedLocator([1e4,1e5,1e6,1e7]))
    ax.xaxis.set_major_formatter(FixedFormatter(["10k","100k","1M","10M"]))
    ax.yaxis.set_major_locator(FixedLocator([1,10,100,1000,10000,100000,1000000]))
    ax.yaxis.set_major_formatter(FixedFormatter(["1","10","100","1k","10k","100k","1M"]))
    for sp in ax.spines.values(): sp.set_visible(False)
    ax.annotate("",xy=(1.0,0.0),xytext=(0.0,0.0),xycoords="axes fraction",arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=1.8,shrinkA=0,shrinkB=0),clip_on=False)
    ax.annotate("",xy=(0.0,1.0),xytext=(0.0,0.0),xycoords="axes fraction",arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=1.8,shrinkA=0,shrinkB=0),clip_on=False)
    ax.text(0.91,0.015,"输入状态数",transform=ax.transAxes,ha="right",va="bottom",fontsize=20,color=INK)
    ax.text(0.035,0.70,"耗时(ms，对数)",transform=ax.transAxes,ha="center",va="center",rotation=90,fontsize=17,color=INK,linespacing=1.35)
    ax.text(0.05,0.995,"DFA 最小化耗时(双对数坐标)",transform=ax.transAxes,ha="left",va="top",fontsize=20,color=INK)
    ax.grid(True,which="major",color=GRID,linewidth=1.0,zorder=0); ax.set_axisbelow(True)
    ax.axhspan(1e6,10**6.5,color="white",zorder=1.5)
    ax.axhline(1e6,color=GRID,linewidth=1.0,zorder=1.6)
    ax.tick_params(labelsize=18,colors=INK)
    for s in ("top","right"): ax.spines[s].set_visible(False)
    ax.set_ylim(0.2,10**6.5)
    hs,ls=ax.get_legend_handles_labels()
    order=["brics","Lucene","Hyperscan32","libfsm","AutomataLib","OpenFST","MATA","foma","topling adfa"]
    idx=[ls.index(n) for n in order]
    leg=ax.legend([hs[i] for i in idx],[ls[i] for i in idx],fontsize=12,frameon=False,loc="upper left",bbox_to_anchor=(0.015,0.47),handletextpad=-0.2,labelspacing=0.25)
    for line in leg.get_lines():
        line.set_markersize(3)
        if line.get_marker() == "+":
            line.set_marker("+"); line.set_markeredgewidth(0.7); line.set_markersize(5)
        elif line.get_marker() == "x":
            line.set_markeredgewidth(0.7); line.set_markersize(3.75)
    fig.subplots_adjust(left=0.15,right=0.98,top=0.90,bottom=0.12)
    save(fig,"fig6a-real-time.svg")

    fig,ax=plt.subplots(figsize=(6.8,6.2),dpi=100)
    impls=["LOUDS","topling VM","topling graph","OpenFST","libfsm","Lucene","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("正则 DFA 136k",[None,42.16,714.7,2793.9,688.4,152.1,2706,12218,997.6,1088.0],C["java"],"+"),
            ("词典 318k→55k",[2.58,4.0,16.9,125.7,176.2,40.1,35.5,218.3,117.5,224.1],C["graph"],"o"),
            ("中文纠错 458k→100k",[2.53,4.0,13.8,117.8,154.5,33.4,28.5,185.6,688.5,624.0],C["lf"],"^"),
            ("公共后缀表 87k→17k",[3.29,7.99,11.80,113.5,154.1,26.57,24.8,166.3,1062,640.1],C["louds"],"v"),
            ("维基标题 19.5M→6.2M",[2.92,6.42,10.23,101.4,None,None,20.7,150.07,None,None],C["vm"],"D"),
            ("标识符 1.9M→676k",[2.13,4.0,10.3,109.8,134.6,25.4,21.0,151.3,275.2,368.0],C["fst"],"s")]
    suf=next((vals for lab,vals,_,_ in series if lab.startswith("公共后缀表")), None)
    order=sorted(range(len(impls)), key=lambda i: (suf is None or suf[i] is None, -(suf[i] or 0) if suf else 0))
    for idx in order:
        impl=impls[idx]
        xs=[]; ys=[]
        for lab,vals,col,mark in series:
            v=vals[idx] if idx < len(vals) else None
            if v is None: continue
            key=next((k for k in STATE if lab.startswith(k)),None)
            if key is None: continue
            xs.append(STATE[key]); ys.append(v)
        col,mark=IMPL_STYLE[idx % len(IMPL_STYLE)]
        ax.plot(xs,ys,mark,color=col,markersize=2.5,linestyle="none",label=impl)
    for ln in ax.lines:
        if ln.get_marker() == "+": ln.set_markeredgewidth(0.7); ln.set_markersize(5)
        elif ln.get_marker() == "x": ln.set_markeredgewidth(0.7); ln.set_markersize(3.75)
    ax.set_xscale("log"); ax.set_yscale("log")
    hi=max(v for _,vals,_,_ in series for v in vals if v is not None)
    import math
    top=10**math.ceil(math.log10(hi*1.2))
    ax.set_xlim(1.5e3,3e7); ax.set_ylim(0.2,top)
    ax.xaxis.set_major_locator(FixedLocator([1e4,1e5,1e6,1e7]))
    ax.xaxis.set_major_formatter(FixedFormatter(["10k","100k","1M","10M"]))
    yt=[10**k for k in range(0,int(math.log10(top))+1)]
    yl={1:"1",10:"10",30:"30",100:"100",300:"300",1000:"1k",3000:"3k",10000:"10k",100000:"100k",1000000:"1M",10000000:"10M",100000000:"100M",1000000000:"1G",10000000000:"10G"}
    ax.yaxis.set_major_locator(FixedLocator(yt)); ax.yaxis.set_major_formatter(FixedFormatter([yl.get(int(v),str(int(v))) for v in yt]))
    ax.text(0.91,0.015,"输入状态数",transform=ax.transAxes,ha="right",va="bottom",fontsize=20,color=INK)
    ax.text(0.035,0.70,"每状态字节(对数)",transform=ax.transAxes,ha="center",va="center",rotation=90,fontsize=17,color=INK,linespacing=1.35)
    ax.text(0.05,0.995,"最小化后每状态字节",transform=ax.transAxes,ha="left",va="top",fontsize=20,color=INK)
    ax.grid(True,which="major",color=GRID,linewidth=1.0); ax.set_axisbelow(True)
    ax.tick_params(labelsize=18,colors=INK)
    for sp in ax.spines.values(): sp.set_visible(False)
    ax.annotate("",xy=(1.0,0.0),xytext=(0.0,0.0),xycoords="axes fraction",arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=1.8,shrinkA=0,shrinkB=0),clip_on=False)
    ax.annotate("",xy=(0.0,1.0),xytext=(0.0,0.0),xycoords="axes fraction",arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=1.8,shrinkA=0,shrinkB=0),clip_on=False)
    leg=ax.legend(fontsize=12,frameon=False,loc="upper left",bbox_to_anchor=(0.015,0.47),handletextpad=0.2,labelspacing=0.25,handlelength=0.5,markerscale=1.0)
    for line in leg.get_lines():
        if line.get_marker() == "+": line.set_markeredgewidth(0.7); line.set_markersize(5)
        elif line.get_marker() == "x": line.set_markeredgewidth(0.7); line.set_markersize(3.75)
    fig.subplots_adjust(left=0.15,right=0.98,top=0.90,bottom=0.12)
    save(fig,"fig6b-real-size.svg")


STATE={"英文词典":318510,"词典":318510,"中文纠错":458345,"标识符":1903294,
       "维基标题":19530829,"公共后缀表":86825,"正则 DFA":135612}
IMPL_STYLE=[("#2F6DB3","o"),("#D9822B","s"),("#8A8F98","^"),("#9B3D8F","+"),
            ("#3A9A5B","x"),("#123E6B","D"),("#7FB3E8","v"),("#7A4E9E","P"),
            ("#B03A2E","*"),("#8C5A2B","<"),("#0F766E",">"),("#A16207","h")]

def line_impl_fig(title, ylabel, impls, series, fname, legend_loc="upper left", legend_anchor=(0.06,0.52), title_x=0.05, handlepad=-0.2, legend_order=None, legend_ncol=1, y_min_tick=1, y_max=None, extra_y_ticks=None, omit_y_ticks=None, legend_anchor_override=None, legend_fontsize=12, legend_labelspacing=0.25):
    fig,ax=plt.subplots(figsize=(6.8,6.2),dpi=100)
    suf=next((vals for lab,vals,_,_ in series if lab.startswith("公共后缀表")), None)
    order=sorted(range(len(impls)), key=lambda i: (suf is None or suf[i] is None, -(suf[i] or 0) if suf else 0))
    for idx in order:
        impl=impls[idx]
        xs=[]; ys=[]
        for lab,vals,col,mark in series:
            v=vals[idx] if idx < len(vals) else None
            if v is None: continue
            key=next((k for k in STATE if lab.startswith(k)),None)
            if key is None: continue
            xs.append(STATE[key]); ys.append(v)
        col,mark=IMPL_STYLE[idx % len(IMPL_STYLE)]
        ax.plot(xs,ys,mark,color=col,markersize=2.5,linestyle="none",label=impl)
    for ln in ax.lines:
        if ln.get_marker() == "+": ln.set_markeredgewidth(0.7); ln.set_markersize(5)
        elif ln.get_marker() == "x": ln.set_markeredgewidth(0.7); ln.set_markersize(3.75)
    ax.set_xscale("log"); ax.set_yscale("log")
    hi=max(v for _,vals,_,_ in series for v in vals if v is not None)
    import math
    top=y_max if y_max else 10**math.ceil(math.log10(hi*1.2))
    ax.set_xlim(1.5e3,3e7); ax.set_ylim(y_min_tick/3,top)
    ax.xaxis.set_major_locator(FixedLocator([1e4,1e5,1e6,1e7]))
    ax.xaxis.set_major_formatter(FixedFormatter(["10k","100k","1M","10M"]))
    yt=sorted(set([10**k for k in range(int(math.log10(y_min_tick)),int(math.log10(top))+1)] + list(extra_y_ticks or [])) - set(omit_y_ticks or []))
    yl={1:"1",10:"10",30:"30",100:"100",300:"300",1000:"1k",3000:"3k",10000:"10k",100000:"100k",1000000:"1M",10000000:"10M",100000000:"100M",1000000000:"1G",10000000000:"10G"}
    ax.yaxis.set_major_locator(FixedLocator(yt)); ax.yaxis.set_major_formatter(FixedFormatter([yl.get(int(v),str(int(v))) for v in yt]))
    ax.text(0.91,0.015,"输入状态数",transform=ax.transAxes,ha="right",va="bottom",fontsize=20,color=INK)
    ax.text(0.035,0.70,ylabel,transform=ax.transAxes,ha="center",va="center",rotation=90,fontsize=17,color=INK,linespacing=1.35)
    ax.text(title_x,0.995,title,transform=ax.transAxes,ha="left",va="top",fontsize=20,color=INK)
    ax.grid(True,which="major",color=GRID,linewidth=1.0); ax.set_axisbelow(True)
    ax.tick_params(labelsize=18,colors=INK)
    for sp in ax.spines.values(): sp.set_visible(False)
    ax.annotate("",xy=(1.0,0.0),xytext=(0.0,0.0),xycoords="axes fraction",arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=1.8,shrinkA=0,shrinkB=0),clip_on=False)
    ax.annotate("",xy=(0.0,1.0),xytext=(0.0,0.0),xycoords="axes fraction",arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=1.8,shrinkA=0,shrinkB=0),clip_on=False)
    leg=ax.legend(fontsize=legend_fontsize,frameon=False,loc="upper left",bbox_to_anchor=legend_anchor_override or (0.015,0.47),handletextpad=0.2,labelspacing=legend_labelspacing,ncol=1,handlelength=0.5,markerscale=1.0)
    for line in leg.get_lines():
        if line.get_marker() == "+": line.set_markeredgewidth(0.7); line.set_markersize(5)
        elif line.get_marker() == "x": line.set_markeredgewidth(0.7); line.set_markersize(3.75)
    fig.subplots_adjust(left=0.15,right=0.98,top=0.90,bottom=0.12)
    save(fig,fname)

def fig_peak():
    impls=["topling","OpenFST","libfsm","Lucene","brics","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("英文词典",[7.3,13.4,15.0,1815.0,None,55.1,56.2,97.5,307.4],C["graph"],"o"),
            ("中文纠错",[9.1,18.9,19.9,1705.7,None,79.5,80.9,546.5,1790.0],C["fst"],"s"),
            ("标识符",[38.1,76.2,80.8,12637.3,None,329.3,360.9,1217.5,3940.1],C["lf"],"^"),
            ("维基标题",[460.7,795.3,None,None,None,3378.9,3603.2,None,None],C["vm"],"D"),
            ("公共后缀表",[1.9,3.8,3.8,2181.5,1563.1,15.2,14.6,120.1,361.6],C["louds"],"v"),
            ("正则 DFA",[187.7,643.3,90.1,3211.2,None,550.9,3290.6,412.6,1008.8],C["java"],"+")]
    line_impl_fig("峰值额外堆","MB（对数）",impls,series,"fig7-peak.svg","upper right",(0.99,0.45),0.20,0.8)


def fig_memtime():
    impls=["topling","OpenFST","libfsm","Lucene","brics","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("英文词典",[0.263,11.5,57.8,18664,None,10.5,33.2,45.9,986.1],C["graph"],"o"),
            ("中文纠错",[0.309,26.2,1118,273823,None,25.3,72.8,1784,30940],C["fst"],"s"),
            ("标识符",[7.79,742.6,33795,2298257,None,605.6,1443,11748,1654964],C["lf"],"^"),
            ("维基标题",[1773.0,107682.0,None,None,None,80742.0,163856.0,None,None],C["vm"],"D"),
            ("公共后缀表",[0.0095,0.65,4.54,13109,48112,0.29,1.33,60.5,812.9],C["louds"],"v"),
            ("正则 DFA",[160.7,6668.7,1005.9,120029.0,None,1981.0,44281.0,1016.0,35940.0],C["java"],"+")]
    line_impl_fig("内存 × 时间","MB·s（对数）",impls,series,"fig8-memtime.svg","upper right",(0.99,0.45),0.20,0.8)


def fig_size():
    impls=["topling graph","LOUDS","VM","OpenFST","libfsm","brics","Lucene","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("英文词典",[932104,315330,738668,6930240,9714288,None,2105241,1958384,12035664,6473728,12352832],C["graph"],"o"),
            ("中文纠错",[1378020,449002,1023772,11769648,15444496,None,3175017,2846784,18555984,68786632,62363728],C["fst"],"s"),
            ("标识符",[6979096,1891475,4521236,74194304,90988464,None,16348929,14205920,102263952,186002832,248785664],C["lf"],"^"),
            ("公共后缀表",[204244,57004,138340,1965808,2667968,4881264,460057,429216,2878432,18383072,11082912],C["louds"],"v"),
            ("维基标题",[63893316,18205303,40088828,633096448,None,None,None,129524640,937070784,None,None],C["vm"],"D"),
            ("正则 DFA",[96919884,None,5717788,378888224,93350480,None,None,366985344,1657001904,135286384,147549856],C["java"],"+")]
    line_impl_fig("最小化后尺寸","字节（对数）",impls,series,"fig9-size.svg","upper right",(0.82,0.52),0.20,0.8,["正则 DFA","英文词典","中文纠错","公共后缀表","维基标题","标识符"],1,10000,1e10,legend_anchor_override=(0.015,0.515))


def fig_match():
    impls=["topling DA","topling graph","topling VM","topling LOUDS","OpenFST","libfsm","Lucene","brics","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("英文词典",[23.8,74.4,139.7,335.8,28.7,229.4,77.9,None,21.0,355.2,132.1,49.0],C["graph"],"o"),
            ("中文纠错",[22.9,56.5,107.8,288.3,25.4,196.8,93.4,None,25.0,303.0,143.4,56.4],C["fst"],"s"),
            ("标识符",[49.0,89.1,107.5,307.6,70.9,365.0,311.7,None,57.5,577.7,235.2,122.5],C["lf"],"^"),
            ("公共后缀表",[35.5,64.6,83.3,247.0,32.0,234.9,103.6,1613.0,29.8,314.5,180.8,67.1],C["louds"],"v"),
            ("维基标题",[102.5,120.1,138.9,536.6,96.7,None,None,None,101.8,None,None,None],C["vm"],"D"),
            ("正则 DFA",[None,377.5,203.7,None,89.2,385.6,352.0,None,80.4,1372.4,393.3,118.0],C["java"],"+")]
    line_impl_fig("整词匹配耗时","ns/key（对数）",impls,series,"fig10-match.svg","upper right",(0.89,0.33),0.05,0.8,["正则 DFA","维基标题","标识符","中文纠错","英文词典","公共后缀表"],1,10,3000,[30,300,3000],[10000],legend_anchor_override=(0.06,0.515),legend_fontsize=10.5,legend_labelspacing=0.15)


def fig_bug():
    fig=plt.figure(figsize=(6.0,3.0),dpi=100)
    ax=fig.add_axes([0,0,1,1]); ax.set_xlim(0,1); ax.set_ylim(0,1)
    ax.set_aspect("equal"); ax.axis("off")
    pos={0:(0.16,0.50),1:(0.76,0.66),2:(0.76,0.34)}
    for i,(x,y) in pos.items():
        ax.add_patch(Circle((x,y),0.085,facecolor="white",edgecolor=INK,linewidth=2.0,zorder=3))
        if i!=0:
            ax.add_patch(Circle((x,y),0.070,facecolor="none",edgecolor=INK,linewidth=1.4,zorder=3))
        ax.text(x,y,str(i),ha="center",va="center",fontsize=28,color=INK,zorder=4)
    ax.annotate("",xy=(0.075,0.50),xytext=(-0.075,0.50),annotation_clip=False,arrowprops=dict(arrowstyle="-|>",color=INK,lw=2.2,mutation_scale=24))
    for dst,lab in [(1,"a"),(2,"b")]:
        x0,y0=pos[0]; x1,y1=pos[dst]
        ax.annotate("",xy=(x1-0.085,y1),xytext=(x0+0.085,y0),
                    arrowprops=dict(arrowstyle="-|>",color=C["graph"],lw=2.0,mutation_scale=14),zorder=2)
        mx=(x0+x1)/2; my=(y0+y1)/2
        ax.text(mx+0.015,my+(0.105 if dst==1 else -0.105),lab,ha="center",va="center",fontsize=30,color=C["graph"])
    save(fig,"fig11-libfsm.svg")


def fig_matchcost():
    impls=["topling DA","topling graph","topling VM","topling LOUDS","OpenFST","libfsm","Lucene","brics","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("英文词典",[61.5,69.3,103.2,105.9,164.5,2228.5,164.0,None,120.2,4275,603,605.3],C["graph"],"o"),
            ("中文纠错",[84.3,77.9,110.4,129.4,1289.5,3039.5,296.5,None,1268.7,5623,12705,3516],C["fst"],"s"),
            ("标识符",[750.6,621.8,486.0,581.8,12078.7,33210.8,5096.0,None,9789.8,59080,51544,30484],C["lf"],"^"),
            ("维基标题",[16089.8,7673.6,5568.3,9769,142496.7,None,None,None,149982.6,959288,None,None],C["vm"],"D"),
            ("公共后缀表",[25.0,13.2,11.5,14.1,288.1,626.7,47.7,7873.5,267.9,905,3100,743],C["louds"],"v"),
            ("正则 DFA",[None,36587.3,1164.7,None,12387.0,35995.9,7262,None,11162.0,2273000,71558,17403],C["java"],"+")]
    line_impl_fig("整词匹配：内存 × 耗时","MB·ns/key（对数）",impls,series,"fig12-matchcost.svg","lower right",(1.005,0.02),0.044,0.8,["正则 DFA","维基标题","标识符","中文纠错","英文词典","公共后缀表"],1,10,legend_anchor_override=(0.06,0.605))


def fig_matchmem():
    impls=["topling DA","topling graph","topling VM","topling LOUDS","OpenFST","libfsm","Lucene","brics","foma","MATA","AutomataLib","Hyperscan32"]
    series=[("英文词典",[2582976,932104,738668,315330,5733000,9714288,2105241,None,5733000,12035664,6473728,12352832],C["graph"],"o"),
            ("中文纠错",[3681240,1378020,1023772,449002,50766980,15444496,3175017,None,50766980,18555984,68786632,62363728],C["fst"],"s"),
            ("标识符",[15318848,6979096,4521236,1891475,170362836,90988464,16348929,None,170362836,102263952,186002832,248785664],C["lf"],"^"),
            ("维基标题",[156974024,63893316,40088828,18205303,1473596272,None,None,None,1473596272,937070784,None,None],C["vm"],"D"),
            ("公共后缀表",[704896,204244,138340,57004,9003280,2667968,460057,4881264,9003280,2878432,18383072,11082912],C["louds"],"v"),
            ("正则 DFA",[None,96919884,5717788,None,138866688,93350480,20631101,None,138866688,1657001904,135286384,147549856],C["java"],"+")]
    line_impl_fig("整词匹配：内存消耗","字节（对数）",impls,series,"fig13-matchmem.svg","lower right",(1.005,0.02),0.045,0.8,["正则 DFA","维基标题","标识符","中文纠错","英文词典","公共后缀表"],1,100000,legend_anchor_override=(0.06,0.605))


if __name__ == "__main__":
    fig_real()
    fig_peak()
    fig_memtime()
    fig_size()
    fig_match()
    fig_bug()
    fig_matchcost()
    fig_matchmem()

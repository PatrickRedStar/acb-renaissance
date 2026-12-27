#!/usr/bin/env python3
"""Read only HD01 headers and index pairs. No image, shader or process access."""
import argparse
from collections import Counter, defaultdict
import json
import os
from pathlib import Path
import re
import struct
import sys

K = re.compile(r"[0-9a-f]{8}")
FILE = re.compile(r"(?:(\w+)_)?([0-9a-f]{8})\.tex")
ROLE = {"dif":"diffuse", "veg":"vegetation", "nrm":"normal", "spc":"specular", "ui":"ui"}
AUX = {"w":"height_w", "h":"height_h", "s":"aux_s", "f":"far_f"}
FORMATS = {b"DXT1":("DXT1",8,4), b"DXT3":("DXT3",16,4), b"DXT5":("DXT5",16,4),
           struct.pack("<I",50):("L8",1,1), struct.pack("<I",21):("A8R8G8B8",4,1),
           struct.pack("<I",22):("X8R8G8B8",4,1)}
# First matching group wins. Roof and wood proxies are deliberately separate.
GROUPS = (
    ("metal_roof",r"metal.*roof|roof.*metal"),
    ("terracotta_candidate",r"terra[_ ]?cott|terre[_ ]?cui|roof.*tiles?|tiles?.*roof|clay|vase|ceramic|pottery|amphor"),
    ("other_roof",r"roof"),
    ("masonry",r"brick|briq|mason|stonewall|wall[_ ]?stone"),
    ("plaster_wall",r"stuc|plaster|wall"),
    ("stone",r"rock|stone|marble|marbre|pietr|cobble"),
    ("vegetation",r"(?:^|_)(?:veg|trunk|bush|leaf|leaves|grass|tree|forest|plant|flower)"),
    ("wood",r"wood|timber|plank|bois|lumber"),
    ("possible_wood",r"door|shutter|fence|beam|ladder|scaff|crate|barrel"),
    ("ground",r"floor|ground|road|sand|soil|pavement|gravel|terrain"),
    ("character",r"^cr_|cloth|hair|head|body|hand|skin|ezio"),
    ("metal",r"metal|iron|bronze|steel"),
)
PATTERNS = [(group,re.compile(expr,re.I)) for group,expr in GROUPS]

def family(label):
    for group,rx in PATTERNS:
        if rx.search(label):
            return group
    return "other"

def load_json(path):
    if path is None:
        return {}
    obj=json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(obj,dict):
        raise ValueError("Expected a JSON object")
    return obj

def normalise(items):
    return {k.lower():v for k,v in items.items() if isinstance(k,str) and K.fullmatch(k.lower())}

def header(path,size):
    # Buffered read(20) would fetch a larger block. Do not fetch payload bytes.
    with path.open("rb",buffering=0) as f:
        h=f.read(20)
    if len(h)!=20:
        return 0,0,"unknown",0,"short_header"
    magic,w,y,fmt,levels=struct.unpack("<4sII4sI",h)
    if magic!=b"HD01":
        return 0,0,"unknown",0,"bad_magic"
    if not w or not y or levels<1 or levels>max(w,y).bit_length():
        return w,y,"unknown",levels,"invalid_dimensions_or_mip_count"
    if fmt not in FORMATS:
        return w,y,"unknown",levels,"unsupported_format"
    label,unit,block=FORMATS[fmt]
    expected=20
    for i in range(levels):
        a,b=max(1,w>>i),max(1,y>>i)
        expected+=unit*((a+block-1)//block)*((b+block-1)//block)
    return w,y,label,levels,"ok" if size==expected else "payload_size_mismatch"

def index_summary(path,base):
    if not path.is_file() or path.is_symlink():
        return None,None
    with path.open("rb",buffering=0) as fp:
        raw=fp.read()
    rows=list(struct.iter_unpack("<II",raw[:len(raw)//8*8]))
    targets={f"{k:08x}" for _,k in rows}
    return targets,dict(rows=len(rows), trailing_bytes=len(raw)%8, unique_input_crc=len({r for r,_ in rows}),
        strictly_increasing_input_crc=all(a[0]<b[0] for a,b in zip(rows,rows[1:])),
        distinct_targets=len(targets),missing_target_files=len(targets-base),
        missing_examples=sorted(targets-base)[:10],base_files_without_direct_index_row=len(base-targets))

def dim(w,h):
    return f"{w}x{h}"

def scale(w,h,orig):
    if not orig:
        return "unknown"
    a,b=orig[1:3]
    if not (isinstance(a,int) and isinstance(b,int) and a>0 and b>0):
        return "unknown"
    if w*b==h*a:
        return f"{w/a:g}x"
    return "different_aspect"

def main(root,names_path=None,seen_path=None):
    names=normalise(load_json(names_path))
    seen_input=load_json(seen_path)
    seen=normalise(seen_input.get("seen",{}))
    frames=normalise(seen_input.get("frames",{}))
    if any(not isinstance(n,list) or len(n)<6 or not isinstance(n[0],str) for n in names.values()):
        raise ValueError("Expected names[key] = [label,width,height,...,role,...]")
    if any(type(n) is not int or n<0 for n in seen.values()):
        raise ValueError("Expected seen.seen[key] = nonnegative integer")
    if any(not isinstance(v,list) for v in frames.values()):
        raise ValueError("Expected seen.frames[key] = array")
    counts=Counter()
    def bucket():
        return dict(files=0,bytes=0,resolution=Counter(),long_side=Counter(),format=Counter(),mips=Counter())
    overall=bucket()
    by_role=defaultdict(bucket)
    status=Counter()
    problems=[]
    base={}
    side=defaultdict(set)
    extras=Counter()
    def update(b):
        b["files"]+=1
        b["bytes"]+=size
        b["resolution"][dim(w,h)]+=1
        b["long_side"][str(max(w,h))]+=1
        b["format"][fmt]+=1
        b["mips"][str(levels)]+=1
    with os.scandir(root) as files:
        for entry in sorted(files,key=lambda e:e.name):
            if not entry.is_file(follow_symlinks=False):
                counts["excluded_nonregular"]+=1
                continue
            name=entry.name.lower()
            size=entry.stat(follow_symlinks=False).st_size
            counts["regular_files"]+=1
            counts["all_file_bytes"]+=size
            if not name.endswith(".tex"):
                extras["index_bytes" if name=="index.bin" else "other_non_tex_bytes"]+=size
                continue
            w,h,fmt,levels,check=header(Path(entry.path),size)
            status[check]+=1
            match=FILE.fullmatch(name)
            group="named_utility"
            if match:
                prefix,key=match.groups()
                if prefix:
                    group=AUX.get(prefix,"other_aux")
                    side[group].add(key)
                else:
                    if key in base:
                        raise ValueError("Duplicate key in base files")
                    group=ROLE.get(names[key][5],"other_role") if key in names else "unclassified"
                    base[key]=(w,h,fmt,size,group)
            if check!="ok" and len(problems)<16:
                problems.append(dict(file=name if match else "(utility)",check=check))
            update(overall)
            update(by_role[group])
    keys=set(base)
    targets,index=index_summary(root/"index.bin",keys)
    sample=set(seen)
    summaries={}
    for group in sorted({b[4] for b in base.values()}):
        group_keys={k for k in keys if base[k][4]==group}
        summaries[group]={
            "observed_keys":len(group_keys&sample) if seen_path else None,
            "direct_index_targets":len(group_keys&targets) if targets is not None else None,
            "linear_size_vs_source":Counter(scale(*base[k][:2],names.get(k)) for k in group_keys),
        }
    side_coverage={kind:dict(unique_keys=len(aux),no_matching_base=len(aux-keys),
                             observed_base_keys=len(aux&sample) if seen_path else None)
                   for kind,aux in side.items()}
    materials=defaultdict(list)
    normals=defaultdict(list)
    for k in sorted(keys&names.keys()):
        label=names[k][0]
        if base[k][4]=="normal":
            normals[re.sub(r"_?normalmap$","",label.lower())].append(k)
        if base[k][4] in ("diffuse","vegetation"):
            materials[family(label)].append(k)
    height=side.get("height_w",set())
    def normal_keys(k):
        return normals.get(re.sub(r"_?diffusemap$","",names[k][0].lower()),[])
    def details(k):
        w,h,f,_,_=base[k]
        row=dict(key=k,source=dim(*names[k][1:3]),hd=dim(w,h),format=f,
                 w_height=k in height,h_height=k in side.get("height_h",set()),
                 name_matched_normal_keys=normal_keys(k))
        if targets is not None:
            row["indexed"]=k in targets
        if seen_path:
            row.update(sample_count=seen.get(k,0),sample_frames=len(set(frames.get(k,[]))))
        return row
    grouped={}
    choices={}
    for group,items in materials.items():
        subset=set(items)
        grouped[group]=dict(base_files=len(items),hd_bytes=sum(base[k][3] for k in items),
            resolution=Counter(dim(*base[k][:2]) for k in items),
            normal_by_name=sum(bool(normal_keys(k)) for k in items),
            w_height=len(subset&height),
            h_height=len(subset&side.get("height_h",set())),
            direct_index_targets=len(subset&targets) if targets is not None else None,
            sample_keys=len(subset&sample) if seen_path else None,
            sample_keys_with_w_height=len(subset&sample&height) if seen_path else None,
            sample_count=sum(seen.get(k,0) for k in items) if seen_path else None)
        if group in ("terracotta_candidate","masonry","stone","wood","possible_wood","plaster_wall"):
            items=sorted(items,key=lambda k:(-seen.get(k,0),-len(set(frames.get(k,[]))),
                                              targets is not None and k not in targets,k))
            choices[group]=[details(k) for k in items[:8]]
    return {
        "schema":1,"scope":dict(counts,**extras),
        "header_status":status,"header_examples":problems,
        "all_tex":overall,"by_file_class":by_role,"index":index,
        "primary":dict(files=len(keys),keys_with_names=len(keys&names.keys()),
                     names_without_file=len(names.keys()-keys) if names_path else None,
                     by_role=summaries),
        "auxiliary":side_coverage,
        "sample":dict(keys=len(sample),keys_in_primary=len(sample&keys),keys_with_names=len(sample&names.keys()),
                      keys_in_index=len(sample&targets) if targets is not None else None,
                      distinct_frames=len({s for seq in frames.values() for s in seq}),
                      observed_count=sum(seen.values())) if seen_path else None,
        "named_materials":grouped,"candidate_keys":choices,
        "interpretation":[
            "All .tex files are counted once. Only 20 header bytes and file length are checked. No payload verification.",
            "Bytes include mip levels on disk. They do not measure memory residency or rendering cost.",
            "Direct index coverage compares target keys, not CRC aliases or all dynamic uses.",
            "Material groups use names of diffuse and vegetation maps. Normal matches use name stems only. Proxies require visual verification.",
            "Sample frequencies are imported binding counts, not pixel contributions, exposure time or visual defects."
        ]}
if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("gfx_hd",type=Path)
    cli.add_argument("--names",type=Path)
    cli.add_argument("--seen",type=Path)
    args=cli.parse_args()
    try:
        result=main(args.gfx_hd,args.names,args.seen)
    except (OSError,ValueError,TypeError,AttributeError) as err:
        cli.error(str(err))
    print(json.dumps(result,ensure_ascii=False,indent=2,sort_keys=True))

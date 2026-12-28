"""Create a local status page using the matching lab evidence and owner gallery."""
import argparse
from datetime import datetime
import hashlib
from html import escape
import json
from pathlib import Path
import re
from zoneinfo import ZoneInfo

ROOT=Path(__file__).resolve().parents[1]
def latest(name):
    files=sorted((ROOT/'docs').glob(name+'-[0-9][0-9].json'))
    return json.loads(files[-1].read_text())
def data(name):
    return json.loads((ROOT/'docs'/(name+'.json')).read_text())
def num(n):
    return f'{n:,}'.replace(',',' ')
def delta(path):
    a=path['base']['count']
    b=path['trial']['count']
    if path['repeat_changed'] or a<=0:
        raise ValueError('Unstable motion fixture')
    return f'{100*(b-a)/a:+.1f} %'.replace('-', '−').replace('.', ',')
def tone_rows(bundle, group='tone'):
    maps=data(group+'-01')['items']
    actual=json.loads((bundle/'pack.json').read_text())['files']
    report=data(group+'-light')
    if set(report['keys'])!={i['diffuse'] for i in maps}:
        raise ValueError('Different lighting cohort')
    kinds={'stone':'Камень','metal':'Металл','ground':'Покрытие','marble':'Мрамор','masonry':'Кладка','wood':'Дерево'}
    rows=[]
    for item in maps:
        key=item['diffuse']
        light=report['keys'][key]
        if not (actual[key+'.tex']['result']==item['result'] and item['normal']==light['normal']):
            raise ValueError('Different tone map')
        delta=light['next'][0]-light['previous'][0]
        rows.append((delta,f'<tr><td>{escape(kinds[item["kind"]])}</td><td>{escape(key)}</td>'
                           f'<td>{num(light["previous"][0])}</td><td>{num(light["next"][0])}</td></tr>'))
    return ''.join(row for _,row in sorted(rows))

def edge_plot(report,distance):
    groups=[g for g in report['groups'] if g['distance']==distance]
    if report['angle_step']!=11.25 or len(groups)!=4:
        raise ValueError('Unexpected light test')
    panels=[]
    for group in groups:
        kind={'lamp':'Фонарь','fire':'Огонь'}[group['source']]
        motion='движение' if group['motion'] else 'покой'
        pairs=group['outer_by_angle']
        if (len(pairs)!=32 or any(len(pair)!=2 or not all(type(n)==int and 0<n<=4000 for n in pair)
                                  for pair in pairs)):
            raise ValueError('Invalid plot data')
        before,after=[max(column) for column in zip(*pairs)]
        if [before,after]!=group['worst']['outer']:
            raise ValueError('Peak mismatch')
        label=f'{kind}, {motion}'
        delta=100*(after-before)/before
        panels.append(f'<figure><h3>{label} <strong>{delta:+.0f} %</strong></h3>'
                      f'<svg role="img" aria-label="{label}. Пик {before} и {after}" viewBox="0 0 360 142">'
                      '<path d="M8 9H349M8 61H349M8 113H349" stroke="#424c42" />')
        for col,color in enumerate(('#dfb784','#7cdbc4')):
            coords=' '.join(f'{8+11*i},{113-p[col]*.026:.2f}' for i,p in enumerate(pairs))
            panels.append(f'<polyline points="{coords}" stroke="{color}" stroke-width="2.3" fill="none"/>')
        for i in (0,8,16,24):
            angle=report['first_angle']+i*90
            panels.append(f'<text x="{8+11*i}" y="133" font-size="12" fill="#c7c5b9">{angle:g}°</text>')
        panels.append(f'</svg><figcaption>Пик по сумме RGB &nbsp; {num(before)} → {num(after)}</figcaption></figure>')
    return ''.join(panels)

def pulse_table(report):
    rows=[]
    for mode,name in [('open','Открытый свет'),('fixed','Стена на месте'),
                      ('moving','Стена в движении')]:
        values=report['by']['mode'][mode]
        a,b,delta=values['aba16']
        if not (a>0 and b>=0 and delta==b-a):
            raise ValueError('Inconsistent particle measurements')
        diff=f'{100*delta/a:+.1f}'.replace('.',',').replace('-','−')
        rows.append(f'<tr><th scope="row">{name}</th><td>{num(a)}</td><td>{num(b)}</td>'
                    f'<td class="new">{diff} %</td></tr>')
    return ''.join(rows)

def staging_view(stream):
    s=stream['stage']['switch']
    if not (s['comparison']=='stage_off_to_on' and
            s['baseline_proxy_sha256']==s['candidate_proxy_sha256']==stream['proxy_sha256'] and
            s['fixture_sha256']==stream['fixture_sha256'] and
            s['module_sha256']==stream['module_sha256'] and
            s['pairs']==stream['stage']['patterns']['series']['matched']==12 and
            s['readback_levels']==306 and not stream['stage']['patterns']['stage-off']['signatures']):
        raise ValueError('Staging comparison does not match the measured proxy')
    controls=s['layouts']
    if [(r['width'],r['height'])for r in controls]!=[(2048,2048),(2048,4096),(4096,2048),(4096,4096)]:
        raise ValueError('Invalid staging comparison layouts')
    def time(t):
        return f'{t:.2f}'.replace('.',',')
    cells=[]
    maximum=max(t for g in controls for p in g['repeats'] for row in p['upload_ms'].values() for t in row)
    if not 0<maximum<1000:
        raise ValueError('Invalid upload duration')
    for g in controls:
        lines=[]
        for pair in g['repeats']:
            v=pair['upload_ms']
            for mode,label,style in [('baseline','Выкл.','old'),('candidate','Вкл.','new')]:
                a,b=v[mode]
                if not 0<a<=maximum or not 0<b<=maximum:
                    raise ValueError('Invalid staging pair')
                bars=''.join(f'<td><i style="width:{100*t/maximum:.2f}%"></i>{time(t)}</td>' for t in (a,b))
                lines.append(f'<tr class="{style}"><td>{int(pair["pair"])} · {label}</td>{bars}</tr>')
        cells.append(f'<figure><h3>{g["width"]} × {g["height"]}</h3>'
                     '<table><thead><tr><th>Пара</th><th>Первая</th><th>Вторая</th></tr></thead>'
                     f'<tbody>{"".join(lines)}</tbody></table></figure>')
    med=controls[-1]['positions']['second']
    wins=s['positions']['second']['upload_ms']['lower']
    return (f'<p>Вторая карта загрузилась быстрее в <strong>{wins} из 12 пар</strong>. '
            f'Для 4096 × 4096 медиана изменилась с {time(med["baseline"]["median"])} до '
            f'<strong>{time(med["candidate"]["median"])} мс</strong>. Первая карта по-прежнему требует выделения памяти.</p>'
            '<details><summary>Сравнить время каждой загрузки</summary>'
            '<p>Миллисекунды на потоке отрисовки. Одна и та же DLL. '
            '<span class="old">Выкл.</span> освобождает память сразу. '
            '<span class="new">Вкл.</span> передаёт её следующей готовой карте того же формата и размера. '
            'В каждой паре две карты уходят в соседние кадры. Проверены 306 уровней детализации в каждом режиме.</p>'
            f'<div class="edge loads">{"".join(cells)}</div></details>')


def chart_grid(chart):
    groups=chart['lights']
    labels=dict(main='Боковой свет',high='Верхний свет',reverse='Встречный свет',oblique='Косой свет')
    if set(groups)!=set(labels) or chart['chart']!=[4096,2048]:
        raise ValueError('Different cliff grid')
    pieces=[]
    totals=[0,0,0]
    for name,title in labels.items():
        rows=groups[name]['count_grid']
        if len(rows)!=32 or any(len(r)!=3 or any(type(n)!=int or not 0<=n<=7*512**2 for n in r) for r in rows):
            raise ValueError('Missing cliff tiles')
        for k,key in enumerate(('base','initial','filtered')):
            value=sum(r[k] for r in rows)
            if value!=groups[name]['summary'][key][0]:
                raise ValueError('Cliff tile counts do not match')
            totals[k]+=value
        cells=[]
        for i,(base,trial,_) in enumerate(rows):
            d=trial-base
            tag='new' if d<0 else 'old' if d>0 else ''
            hint=f'Ряд {1+i//8}, столбец {1+i%8}. Было {num(base)}, стало {num(trial)}'
            label=f'{d:+d}'.replace('-', '−') if d else '0'
            cells.append(f'<span class="{tag}" title="{hint}" aria-label="{hint}">{label}</span>')
        change=sum(r[1]-r[0] for r in rows)
        pieces.append(f'<figure><h3>{title}<b>{num(change).replace("-", "−")}</b></h3>'
                      f'<div class="tilegrid">{"".join(cells)}</div></figure>')
    if totals!=[chart['combined'][key][0] for key in ('base','initial','filtered')]:
        raise ValueError('Cliff total mismatch')
    return ''.join(pieces)


def render(where,bundle):
    bench=latest('bench')
    mesh=latest('mesh-time')
    gaps=latest('gaps')
    edge=latest('edge-light')
    second=latest('edge-holdout')
    points=data('point-motion')
    stream=latest('stream')
    dll='gfx_roma01.dll'
    sha=lambda file:hashlib.sha256(file.read_bytes()).hexdigest()
    h=sha(bundle/'dist'/dll)
    if not (h==sha(ROOT/'dist'/dll)==mesh['candidate']==bench['candidate']==gaps['module_sha256']):
        raise ValueError('Evidence is for different releases')
    # Spikes only change the dressing generator. Keep the original material
    # and light experiments tied to their measured module and separately
    # require the new build's fixture, code, shader and pack comparisons.
    spikes=latest('spikes')
    control=data('bench-20')
    before=control['candidate']
    pack=json.loads((bundle/'pack.json').read_text())
    legacy=dict(pack,module_sha256=before)
    baseline_package=hashlib.sha256((json.dumps(legacy,sort_keys=True,indent=2)+'\n').encode()).hexdigest()
    def proof(name,report):
        encoded=json.dumps(report,sort_keys=True,allow_nan=False).encode()
        return spikes['proof'][name]==hashlib.sha256(encoded).hexdigest()
    if not (spikes['candidate']==h==pack['module_sha256'] and spikes['control']==before and
            spikes['package']==sha(bundle/'pack.json') and spikes['only_changed_source']=='dressing.h' and
            spikes['root_counts']==[2549,1035,512] and spikes['frames']==4160 and
            spikes['all']['changed']==32 and spikes['all']['new']['returns']==0 and
            bench['fixtures']==control['fixtures'] and
            all(sha(ROOT/k)==v for k,v in spikes['inputs'].items()) and
            spikes['viewer']==sha(where/'spikes.html') and not spikes['city_verified'] and not spikes['installed']):
        raise ValueError('Different spike or release evidence')
    lip=latest('cornice-lip')
    first=bench['fixtures']['cornice']['cornice_lip']
    if not (lip['candidate']==h and first==bench['fixtures']['cornicec']['cornice_lip']
            and lip['projected']==first['vertices'] and first['before']==0):
        raise ValueError('Cornice evidence differs')
    if sha(bundle/'dist'/'d3d9.dll')!=gaps['proxy_sha256'] or not gaps['telemetry']['ok']:
        raise ValueError('Proxy check failed')
    if not (points['candidate']==edge['candidate']==before==second['candidate'] and h==stream['module_sha256']
            and proof('point-motion',dict(points,candidate=h))
            and proof('edge-light-09',dict(edge,candidate=h))
            and proof('edge-holdout-09',dict(second,candidate=h))
            and points['math_headers'][1]==sha(ROOT/'next/light/waft_math.h')
            and edge['pixel_sha256']==second['pixel_sha256']
            and (edge['first_angle'],second['first_angle'])==(0,5.625)
            and stream['proxy_sha256']==gaps['proxy_sha256']):
        raise ValueError('Light or upload test for another release')
    batch=data('material-checks')['batch']
    motion=data('motion-relit')
    cross=data('motion-relit-cross')
    if not (batch==json.loads((bundle/'materials.json').read_text())['summary']
            and motion['pairs']==cross['pairs']==batch['pairs']):
        raise ValueError('Pack changed')
    if where.is_relative_to(ROOT) or not (where/'210433.jpg').is_file():
        raise ValueError('Expected the private reference gallery')
    stones=latest('pebble')
    repeated={k:v for k,v in stones.items() if k not in ('candidate','control')}
    repeated['after']=sha(ROOT/'next/dressing/dressing.h')
    stone_reference=data('bench-16')
    if not (stones['candidate']==stone_reference['candidate']
            and bench['fixtures']['dressing']==stone_reference['fixtures']['dressing']
            and stones['after']==spikes['control_header'] and proof('pebble-01',repeated)
            and stones['fixture']==sha(ROOT/'tests/pebble_gpu.c')
            and f"ROME 01 · {stones['candidate'][:12]}" in (where/'pebble.html').read_text()):
        raise ValueError('Different ground geometry in pebble report')
    roof=latest('courses')
    if not (roof['candidate']==data('bench-19')['candidate'] and roof['control']==data('bench-18')['candidate']
            and bench['fixtures']['roof']==data('bench-19')['fixtures']['roof']
            and roof['clay_sha256']==sha(ROOT/'next/surfaces/stone_clay.h')
            and roof['normal_sha256']==sha(bundle/'gfx_r01/c3e1033c.tex')
            and roof['mesh_sha256']==sha(ROOT/'next/surfaces/stone_mesh.h')
            and roof['colour_sha256']==sha(bundle/'gfx_r01/fc1f7b74.tex')
            and roof['candidate_depth']==bench['fixtures']['roof']['local_depth']
            and roof['eaves']['cuts']==100 and (where/'eaves.html').is_file()
            and json.dumps(roof,allow_nan=False) in (where/'courses.html').read_text()):
        raise ValueError('Different roof geometry in course report')
    film=latest('film')
    if not (film['candidate']==data('bench-18')['candidate'] and film['viewer_sha256']==sha(where/'film.html')
            and film['fixture']['film_d9.h']==sha(ROOT/'next/pools/film_d9.h')
            and all(row['changed_coverage']==0 for group in film['groups'].values() for row in group['paths'])):
        raise ValueError('Different puddle evidence')
    atlas=latest('atlas')
    if not (atlas['lab_only'] and atlas['release_pairs_added']==0
            and atlas['viewer_sha256']==sha(where/'atlas.html')
            and atlas['draw_report']==sha(ROOT/'docs/atlas-draws.json')
            and all(atlas['atlas'][k]==sha(ROOT/'tools'/k) for k in ('atlas_rules.py','atlas_surface.cpp'))
            and data('atlas-rebuild')['identical_files']==atlas['files']):
        raise ValueError('Different atlas comparison or rebuild')
    chart,cliff,metal,mixed=map(latest,('cliff-sweep','cliff','metal','atlas-mix'))
    if not (all(r['lab_only'] and r['release_pairs_added']==0 for r in (chart,cliff,metal,mixed))
            and chart['reference']==sha(ROOT/'docs/cliff-01.json')
            and chart['fixture']==sha(ROOT/'tests/cliff_sweep.h')
            and cliff['solver']==sha(ROOT/'tools/cliff_lod.cpp')
            and cliff['reference']==sha(ROOT/'docs/atlas-mix-01.json')
            and metal['reference']==mixed['reference'] and not any(metal['tail']['changed'])
            and not metal['archive']['live_constants'] and len(metal['sweeps'])==48):
        raise ValueError('Different atlas motion studies')
    zinc=latest('zinc')
    refit=latest('zinc-fit')
    replay=latest('zinc-replay')
    roof_view=data('zinc-view')
    if not (all(r['lab_only'] and r['release_pairs_added']==0 for r in (zinc,refit,replay))
            and zinc['fit']==replay['fit']==sha(ROOT/'docs/zinc-fit-01.json')
            and zinc['calls']==sha(ROOT/'docs/zinc-calls.json')
            and zinc['fixture']==sha(ROOT/'tests/zinc_motion.h')
            and zinc['shader']==sha(ROOT/'tests/zinc.hlsl')
            and refit['solver']==sha(ROOT/'tools/zinc_lod.cpp')
            and replay['control']==sha(ROOT/'docs/metal-01.json')
            and replay['fixture']==sha(ROOT/'tests/metal_motion.h')
            and replay['shader']==sha(ROOT/'tests/metal.hlsl')
            and roof_view['source']==sha(ROOT/'docs/zinc-01.json')
            and roof_view['replay']==sha(ROOT/'docs/zinc-replay-01.json')
            and roof_view['template']==sha(ROOT/'tools/zinc_view.html')
            and roof_view['viewer']==sha(where/'zinc.html')
            and all(zinc[k]['combined']['changed_vs_initial']==0 for k in ('top','tail'))):
        raise ValueError('Different folded metal evidence')
    mould=latest('moulding')
    sweep=latest('trim-motion')
    if not (sweep['candidate']==before and sweep['previous']==mould['normal']
            and sweep['colour']==mould['colour'] and sweep['normal']==sha(bundle/'gfx_r01/d8486d16.tex')
            and sweep['fit_source']==sha(ROOT/'tools/trim_lod.cpp')
            and all(sha(ROOT/'tests'/filename)==value for filename,value in sweep['sources'].items())
            and sweep['template']==sha(ROOT/'tools/trim_motion.html')
            and sweep['viewer']==sha(where/'trim-motion.html')):
        raise ValueError('Different trim measurements')
    if not (mould['candidate']==before and mould['depth']==bench['fixtures']['trim2']['moulding']
            and mould['profile']==sha(ROOT/'next/surfaces/stone_moulding.h')
            and mould['mesh']==sha(ROOT/'next/surfaces/stone_mesh.h')
            and mould['fixture']==sha(ROOT/'tests/moulding.c')
            and mould['shader_calls']==sha(ROOT/'docs/trim-calls.json')
            and mould['colour']==sha(bundle/'gfx_r01/9f798707.tex')
            and mould['template']==sha(ROOT/'tools/moulding_view.html')
            and mould['viewer_code']==sha(ROOT/'tests/moulding_view.py')
            and mould['viewer']==sha(where/'moulding.html')):
        raise ValueError('Different moulding evidence')
    road=latest('road')
    if not (road['vs']=='eccbb5a1' and road['shots']==45 and road['chosen']==6
            and road['viewer']==sha(where/'road.html') and road['template']==sha(ROOT/'tools/road_view.html')
            and not road['city_verified'] and not road['installed']
            and all(sha(ROOT/k)==v for k,v in road['sources'].items())
            and all(sha(bundle/'gfx_r01'/(k+'.tex'))==road['inputs'][k+'.tex'] for k in
                    ('55b92664','672b6a85','25beef0d','a4ab8819','a81d52d0','58cfcca4'))
            and all(row['overlap']==row['over']==row['level']==0 for row in road['cases'])):
        raise ValueError('Different paving experiment')
    route=latest('road-route')
    if not (route['control']==sha(ROOT/'docs/road-01.json') and
            route['vs']=='eccbb5a1' and route['ps']=='11120388' and
            route['template']==sha(ROOT/'tools/route_view.html') and
            route['viewer']==sha(where/'route.html') and
            route['calibration']['fixture']==sha(ROOT/'tests/road_tuning.c') and
            all(sha(ROOT/k)==v for k,v in route['sources'].items()) and
            all(route['inputs'].get(k)==v for k,v in road['inputs'].items() if k.endswith(('.tex','.vs'))) and
            route['comparisons']==396 and not route['installed'] and not route['city_verified']):
        raise ValueError('Different mixed road adapter')
    fade=latest('road-fade')
    if not (fade['control']==sha(ROOT/'docs/road-route-01.json') and
            fade['vs']==route['vs'] and fade['ps']==route['ps'] and
            fade['template']==sha(ROOT/'tools/fade_view.html') and
            fade['viewer']==sha(where/'fade.html') and
            all(sha(ROOT/k)==v for group in ('sources','review') for k,v in fade[group].items()) and
            all(route['inputs'].get(k)==v for k,v in fade['inputs'].items() if k!='fade.exe') and
            fade['frames']==99 and fade['distance_frames']==579 and
            [r['family'] for r in fade['cases']]==[1,2,3] and
            all(r['asymmetric']==0 and r['max_spent']<=2600 and r['shader']=='912e5cc4' and
                r['cpu_vs_gpu']==[[0,0,0]]*5 for r in fade['cases']) and
            not fade['installed'] and not fade['city_verified']):
        raise ValueError('Different paving transition test')
    ember=latest('ember')
    if not (ember['control']==sha(ROOT/'docs/point-motion.json') and
            ember['module']==before and ember['preview'] not in (before,h) and
            ember['template']==sha(ROOT/'tools/ember_view.html') and
            ember['viewer']==sha(where/'ember.html') and
            all(sha(ROOT/k)==v for group in ('sources','review') for k,v in ember[group].items()) and
            len(ember['maps'])==6 and all(sha(bundle/'gfx_r01'/k)==v for k,v in ember['maps'].items()) and
            ember['suite'] and ember['suite']['candidate']==ember['preview'] and ember['suite']['count']==24 and
            len(ember['cases'])==144 and ember['gallery_frames']==63 and
            not ember['installed'] and not ember['city_verified']):
        raise ValueError('Different night particle comparison')
    relit=latest('relit')
    combined=data('relit-motion')
    if not (relit['control']==combined['control']==sha(ROOT/'docs/ember-01.json') and
            combined['bench']==sha(ROOT/'docs/relit-01.json') and combined['next']==sha(ROOT/'docs/ember-02.json') and
            combined['summary']==sha(bundle/'materials.json') and combined['package']==baseline_package and
            all(sha(ROOT/k)==v for group in ('sources','review') for k,v in relit[group].items()) and
            relit['template']==sha(ROOT/'tools/relit_view.html') and relit['viewer']==sha(where/'relit.html') and
            len(relit['candidate'])==4 and all(ember['maps'][k]==v for k,v in relit['candidate'].items()) and
            relit['totals']['aba16']['improved']==24 and not relit['installed'] and not relit['city_verified']):
        raise ValueError('Different material light evidence')
    links=[('spikes','Сравнить розетки травы и колосья'),('relit','Сравнить камень и дерево при движении'),
           ('ember','Рассмотреть движение частиц на трёх материалах'),
           ('fade','Сравнить резкое и плавное появление камней'),
           ('route','Пролистать цвет и глубину мостовой с WIDE'),
           ('road','Сравнить рельеф мостовой в первом опыте'),
           ('trim-motion','Сравнить поворот камеры над кладкой'),
           ('moulding','Проверить шесть блоков и профиль каменных поясов'),
           ('zinc','Сравнить блики на сгибах кровли'),
           ('atlas','Сравнить материалы под тремя углами света'),
           ('film','Сравнить отражения при движении камеры'),
           ('courses','Сравнить ряды черепицы при скользящем свете'),
           ('pebble','Повернуть камень и сравнить силуэты'),
           ('coarse','Сравнить восемь фактур под двумя углами света'),
           ('cornice','Рассмотреть выступ карниза в разрезе'),
           ('mix','Проверить мерцание двери и карниза'),('points','Посмотреть отдельную искру по кадрам'),('rtrim','Сравнить рельеф отделки руин'),('fronton','Повернуть свет на фронтоне'),('meadow','Сравнить геометрию растений'),('materials','Сравнить материалы'),
           ('motion','Найти мерцание по ключу'),
           ('lights','Посмотреть смену огней'),('panels','Проверить глубину дверей'),
           ('eaves','Проверить свес крыши'),('index','Открыть архив y6')]
    if not all((where/(k+'.html')).is_file() for k,_ in links):
        raise ValueError('Missing local reports')
    grid=''.join(f'<a href="{k}.html">{caption} <span>↗</span></a>' for k,caption in links)
    rows=''
    for p,label in [('near','Вблизи'),('mid','Средняя дистанция'),('mip','Смена уровней')]:
        a,b=[x['paths'][p] for x in [motion,cross]]
        rows+=f'<tr><td>{label}</td><td>{delta(a)}</td><td>{delta(b)}</td></tr>'
    stamp=datetime.now(ZoneInfo('Europe/Moscow')).strftime('%d.%m.%Y · %H:%M МСК')
    count=len(set(x['key'] for x in mesh['fixtures'].values()))
    pauses=len(gaps['telemetry']['pauses'])
    tested=data('architecture-lab')['colour']['pairs']+data('architecture-extra')['pairs']
    assembly=f'{num(batch["files"])} карт · {num(batch["pairs"])} пар'
    arguments=dict(stamp=stamp,assembly=assembly,count=count,shots=len(bench['fixtures']),
                   atlas_before=num(atlas['motion']['before']),atlas_after=num(atlas['motion']['after']),
                   atlas_texels=num(atlas['changed_texels']),atlas_motions=atlas['motion']['series'],
                   package=h[:12],lab=tested,seen=batch['observed'],pauses=pauses,
                   chunks=mesh['chunks']['n'],p95=str(round(mesh['chunks']['p95_ms'],3)).replace('.',','))
    template=(ROOT/'tools/night_view.html').read_text()
    mixed=combined['particles']['all'][1]
    arguments.update(spikes_before=num(spikes['all']['old']['pulses']),
                     spikes_after=num(spikes['all']['new']['pulses']),spikes_rate_worse=spikes['all']['rate_increased'])
    arguments.update(relit_before=num(mixed['before']),relit_after=num(mixed['after']),
                     relit_better=mixed['lower'],relit_worse=mixed['higher'],relit_equal=mixed['same'])
    ember_stats=ember['totals']['all']
    arguments.update(ember_before=num(ember_stats['net16'][0]),ember_after=num(ember_stats['net16'][1]),
                     ember_worse=ember_stats['aba16_cases'][2],ember_frames=num(ember_stats['frames']))
    jumps=[row['activation']['ge8'] for row in fade['cases']]
    arguments.update(fade_pairs=', '.join(num(r['abrupt'])+' → '+num(r['peak']) for r in jumps),
                     fade_ramp=num(fade['moving_ge8']['ramp']),fade_hard=num(fade['moving_ge8']['switch']))
    measure=route['scores']['all']['ge8']
    arguments.update(route_before=num(measure['native']),route_after=num(measure['adapter']),
                     route_worse=measure['worse'],route_frames=route['comparisons'])
    arguments['road_blend']=num(sum(row['blend'] for row in road['cases']))
    arguments['road_high']=num(sum(row['above9'] for row in road['cases']))
    def samples(mode):
        return [r['motion'][i+mode]['covered']['ge8'] for r in road['cases'] for i in range(0,32,8)]
    raw,chosen=samples(0),samples(road['chosen'])
    arguments['road_less']=sum(y<x for x,y in zip(raw,chosen))
    arguments['road_paths']=len(raw)
    arguments['remaining']=data('relit-review')['three_views']
    for k in ('primary','other'):
        seq=sweep[k]['total']
        arguments['reduction_'+k]=f"{100*(1-seq[3]['ge8']/seq[1]['ge8']):.2f}".replace('.',',')
    directions=film['groups']['main']
    arguments['wet_before'],arguments['wet_after']=map(num,directions['totals']['returns8'])
    arguments['night_before'],arguments['night_after']=[num(directions['paths'][2][v]['returns8'])
                                                       for v in ('before','after')]
    arguments['film_frames']=num(film['frames']*sum(len(g['paths']) for g in film['groups'].values()))
    faces=[p[1] for p in mould['median_faces_mm']]
    arguments.update(block_min=f'{min(faces):.2f}'.replace('.',','),block_max=f'{max(faces):.2f}'.replace('.',','))
    arguments.update(course_before=f"{roof['main']['before']['cross']['crown_mm']:.2f}".replace('.',','),
                     course_after=f"{roof['main']['after']['cross']['crown_mm']:.2f}".replace('.',','),
                     course_changed=num(roof['main']['over5']),course_samples=num(roof['samples']))
    first,second_sweep=stones['primary'],stones['holdout']
    arguments.update(rock_views_changed=sum(row['close_changed'] for group in (first,second_sweep)
                                    for row in group.values()),rock_views=stones['trajectories'],
                     rock_before=num(sum(row['before']['pulses'] for row in first.values())),
                     rock_after=num(sum(row['after']['pulses'] for row in first.values())),
                     rock_returns=sum(row['after']['returns'] for row in first.values()))
    changes=data('coarse-light')['combined']['total']
    arguments.update(prev_count=num(changes['previous'][0]),next_count=num(changes['next'][0]),
                     worse=changes['trials_vs_previous']['count']['worse'],trials=changes['trials'])
    profile=next(r for r in lip['views'] if r['degrees']==0)
    arguments.update(rim_height=f"{profile['peak_mm']:.2f}".replace('.',','),
                     rim_changed=profile['over_10um'],rim_tested=profile['sections'])
    total=data('tone-light')['combined']['total']
    arguments['earlier'],arguments['later']=num(total['previous'][0]),num(total['next'][0])
    arguments['risks']=total['trials_vs_previous']['count']['worse']
    peak=max(r['upload_ms'] for r in stream['large_test']['bulk'])
    arguments['hdpeak']=f'{peak:.2f}'.replace('.',',')
    groups=edge['groups']+second['groups']
    arguments['wins']=sum(g['improved'] for g in groups)
    arguments['count_steps']=len(groups)*32
    totals=points['totals']
    arguments['point_frames']=num(totals['frames'])
    arguments['point_before'],arguments['point_after']=map(num,totals['aba16'][:2])
    arguments['point_rgb']=f"{100*totals['rgb'][2]/totals['rgb'][0]:+.3f}".replace('.',',')
    arguments['point_cases']=totals['cases']
    counts=chart['combined']
    arguments.update(whole_before=num(counts['base'][0]),whole_after=num(counts['initial'][0]),
                     whole_extra=num(counts['filtered'][0]),whole_worse=sum(
                         r[1]>r[0] for g in chart['lights'].values() for r in g['count_grid']),
                     metal_worse=sum(r['stats'][3][0]>r['stats'][0][0] for r in metal['sweeps']),
                     metal_tests=metal['active']['rows'])
    response=zinc['active']
    arguments.update(zinc_from=num(response['initial'][0]),zinc_to=num(response['filtered'][0]),
                     zinc_tests=response['sweeps'],zinc_better=response['vs_initial']['better'],
                     zinc_worse=response['vs_initial']['worse'],zinc_changes=num(refit['additional_texels']),
                     zinc_replay=sum(r['filtered'][0]<r['initial'][0] for r in replay['sweeps']))
    plots=dict(cliffgrid=chart_grid(chart),edge=edge_plot(edge,4),far=edge_plot(edge,8),
               phase=edge_plot(second,4),distant=edge_plot(second,8))
    html=dict(rows=rows,grid=grid,pulses=pulse_table(points),tones=tone_rows(bundle),
              newtones=tone_rows(bundle,'coarse'),load_chart=staging_view(stream),**plots)
    for key,value in dict(arguments,**html).items():
        template=template.replace('@@'+key+'@@',str(value) if key in html else escape(str(value)))
    if '@@' in template:
        raise ValueError('Unresolved placeholder')
    return template

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gallery',type=Path)
    cli.add_argument('bundle',type=Path)
    args=cli.parse_args()
    target=args.gallery.resolve(strict=True)
    doc=render(target,args.bundle)
    page=target/'progress.html'
    if page.exists() and not page.read_text().startswith('<!doctype html><!-- Rome progress -->'):
        raise ValueError('Unknown file')
    for href in re.findall(r'(?:src|href)="([^"]+)"',doc):
        if not (target/href).is_file():
            raise ValueError('Broken local link '+href)
    temp=target/'.progress.new'
    with temp.open('x') as out:
        out.write(doc)
    temp.replace(page)
    print('Updated',page.name)

"""Only these archived pairs have reviewed island guards. No installation."""
PAIRS={
    'cd433d35':('8f3acbf7','stone'),
    '839bd90c':('2bb98f8c','profile'),
    'f0359df5':('64cf99cc','tile'),
    'e8a3f3e4':('efd0a900','metal'),
}
QUEUE_SHA256='d07533f64798f3feda1703dc0cfde2b21288814290367f09db904b035cc8a3fe'
MANIFEST='022bac6ffdb18dcfc41daa139044683d518d95710f65f45284787a81e8575258'


def valid(items):
    return len(items)==len(PAIRS) and {i['diffuse']:(i['normal'],i['kind']) for i in items}==PAIRS


def atlas_queue(request,digest,queue_sha):
    if digest!=MANIFEST or queue_sha!=QUEUE_SHA256 or request.get('schema')!=1:
        raise ValueError('Unverified atlas sources')
    items=[]
    for row in request['items']:
        key=row['diffuse']
        if key not in PAIRS:
            continue
        normal,kind=PAIRS[key]
        if (row['kind']!='review' or row['reason']!='atlas_or_prop' or row['normal']!=normal
                or not 0<row['s0_s1_frames']<=row['s0_s1_calls']
                or row['s0_s1_calls']!=row['calls'] or row['reversed_calls']!=0):
            raise ValueError('Unverified atlas binding')
        items.append(dict(diffuse=key,normal=normal,kind=kind,frames=row['s0_s1_frames'],
                          calls=row['s0_s1_calls']))
    if not valid(items):
        raise ValueError('Expected four distinct, reviewed atlas pairs')
    return dict(schema=1,lab_only=True,approved_for_game=False,items=items)

"""Produce original-name data AFS authoring rows and the per-model range map."""
import json
from pathlib import Path


def emit(output, models):
    archives = {}
    lookup = {}
    def bind(archive, model, role, payload):
        identity = (archive,role,payload['sha256'])
        rows = archives.setdefault(archive,[])
        if identity not in lookup:
            lookup[identity] = len(rows)
            rows.append(dict(kind=role,file='payload/'+payload['sha256'],**payload,
                             **{key:model[key] for key in ('source_offset','source_bytes','source_sha256')}))
        payload['afs_ordinal'] = lookup[identity]

    for model in models:
        if model.get('admitted') is False:
            continue
        arc = 'DATA/'+model['archive']+'.MRG'
        for role,payload in model['streams'].items():
            bind(arc,model,role,payload)
        if model.get('composition'):
            bind(arc,model,'polygon',model['composition']['polygon'])
        variants = model.get('inherited_blend')
        if variants:
            for role in ('src_alpha_inverse_src_alpha','src_alpha_one'):
                bind(arc,model,'polygon',variants[role])
        for clip in model['motions']:
            bind(arc,model,'motion',clip['payload'])
        for surface in model['surfaces']:
            bind(arc,model,'surface',surface['payload'])
            anim = surface['motion']
            if anim:
                for role in ('tracks','cells','cursors'):
                    bind(arc,model,role,anim[role])
    spec = dict(schema='dotrdc-data-afs-input-v1',archives=[
        dict(source=arc,members=members) for arc,members in sorted(archives.items())])
    (output/'data-afs-input.json').write_text(json.dumps(spec,sort_keys=True,indent=2)+'\n')

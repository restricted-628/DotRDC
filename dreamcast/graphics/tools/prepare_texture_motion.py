"""Prepare the admitted NTSC-U inline texture animation commands on the dev PC."""
import struct

def prepare(tracks):
    """Return LE track records, cell coordinates and initial instance cursors."""
    records, cells, states = bytearray(), bytearray(), bytearray()
    for track in tracks:
        kind=track['kind']
        if kind not in (1,3,4,5,6): raise ValueError('unsupported texture animation')
        coords=track['cell_origins']
        period,second=track['parameters']
        if (kind in (1,3,6) and not period) or (kind==3 and not second):
            raise ValueError('zero period')
        if not 1<=len(coords)<=32: raise ValueError('unsupported cell count')
        init=track['initial']
        cell=init if kind==1 else (init>>2) if kind==3 else 0
        direction=((init&3)^2)-2 if kind==3 else 0
        if kind==3 and (direction not in (-1,1) or cell>=32): raise ValueError('swing state')
        if cell>=len(coords): raise ValueError('initial cell')
        enabled=(init&1) if kind in (5,6) else 0
        timer=(second>>8) if kind in (5,6) else 0
        records.extend(struct.pack('<4B7H',kind,track['increment'],track['mask'],len(coords),
                                   period,second,len(cells)//4,*track['size'],*track['destination']))
        for coord in coords: cells.extend(struct.pack('<HH',*coord))
        states.extend(struct.pack('<IbbBB',track['initial_counter'],cell,direction,enabled,timer))
    return bytes(records),bytes(cells),bytes(states)

# JC-1 Mini CRT: check the case model (read only)
# Timeline, sketches, bodies (closed, volume, box), collisions.

import adsk.core, adsk.fusion


def run(_context: str):
    app = adsk.core.Application.get()
    d = adsk.fusion.Design.cast(app.activeProduct)
    tl = d.timeline
    failed = []
    for i in range(tl.count):
        it = tl.item(i)
        if it.healthState != adsk.fusion.FeatureHealthStates.HealthyFeatureHealthState:
            failed.append((it.name, it.errorOrWarningMessage))
    print('Timeline:', tl.count, 'entries, not healthy:', failed)

    loose = []
    for c in d.allComponents:
        for s in c.sketches:
            if not s.isFullyConstrained:
                loose.append(c.name + '/' + s.name)
    print('Sketches not fully constrained:', loose)

    bodies = []
    for occ in d.rootComponent.occurrences:
        for b in occ.bRepBodies:
            bb = b.boundingBox
            print('%-20s %-20s solid=%s visible=%s V=%9.0f mm3  x %.2f..%.2f  y %.2f..%.2f  z %.2f..%.2f' % (
                occ.component.name, b.name, b.isSolid, b.isVisible, b.volume * 1000,
                bb.minPoint.x * 10, bb.maxPoint.x * 10, bb.minPoint.y * 10, bb.maxPoint.y * 10,
                bb.minPoint.z * 10, bb.maxPoint.z * 10))
            if b.isVisible:
                bodies.append(b)

    c = adsk.core.ObjectCollection.create()
    for b in bodies:
        c.add(b)
    ii = d.createInterferenceInput(c)
    res = d.analyzeInterference(ii)
    print('Collisions:', res.count)
    for r in res:
        print('  ', r.entityOne.parentComponent.name + '/' + r.entityOne.name, '<->',
              r.entityTwo.parentComponent.name + '/' + r.entityTwo.name,
              '%.3f mm3' % (r.interferenceBody.volume * 1000))

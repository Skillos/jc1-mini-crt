# JC-1 Mini CRT: case (Autodesk Fusion script)
#
# Creates a new document with user parameters, fully constrained sketches
# and eleven components: Front, Logo (inlay in a second colour), Rueckteil
# (back), Halteleiste_oben/_unten (display brackets), Lautsprecherbuegel
# (speaker bracket), USB_Klemme (USB clamp), Standfuss (stand), Taster
# (button), Drehknopf_1, Drehknopf_2 (knobs). All screws M3 x 10.
#
# Coordinates: centre of the visible display area at the origin, X to the
# right, Y to the back (visible face of the front at y = 0), Z up. Display
# in landscape, USB-C of the board on the right. Dimensions from the
# Waveshare STEP file and a test print.
#
# Printing: front with the visible face on the bed, back on its rear wall,
# brackets on their back, stand on its bottom, button and knobs on their
# front. Logo as a second colour in the first layers of the front.
#
# Parameter and component names are German abbreviations; every parameter
# has an English comment (Modify > Change Parameters).

import adsk.core, adsk.fusion

VI = adsk.core.ValueInput.createByString
P3 = adsk.core.Point3D.create

# Name, Ausdruck, Einheit, Kommentar
PARAMS = [
    # general
    ('wand', '2 mm', 'mm', 'Wall thickness (min. 1.2)'),
    ('fase_unten', '0.4 mm', 'mm', 'Chamfer against elephant foot on faces on the bed (0.3 to 0.5)'),
    ('spiel_steck', '0.2 mm', 'mm', 'Clearance for slide-in parts (amplifier)'),
    # Display (Waveshare STEP, relative to the image centre)
    ('va_b', '58 mm', 'mm', 'Visible image width'),
    ('va_h', '43.6 mm', 'mm', 'Visible image height'),
    ('cg_b', '71.3 mm', 'mm', 'Glass width'),
    ('cg_h', '52.9 mm', 'mm', 'Glass height'),
    ('cg_r', '3 mm', 'mm', 'Glass corner radius'),
    ('cg_x', '2 mm', 'mm', 'Glass centre right of the image centre'),
    ('glas_t', '3.5 mm', 'mm', 'Glass and LCD, thickness from the glass front'),
    ('pl_hinten', '7.1 mm', 'mm', 'Back of the PCB from the glass front'),
    ('hs_xl', '27.35 mm', 'mm', 'Standoffs left of the image centre'),
    ('hs_xr', '32.35 mm', 'mm', 'Standoffs right of the image centre'),
    ('hs_z', '20.45 mm', 'mm', 'Standoffs above and below the image centre'),
    ('hs_d', '4 mm', 'mm', 'Standoff outer diameter (measured on the board)'),
    ('hs_h', '4 mm', 'mm', 'Standoff height above the PCB'),
    # Front
    ('front_b', '98 mm', 'mm', 'Front width'),
    ('front_h', '84 mm', 'mm', 'Front height'),
    ('front_r', '7 mm', 'mm', 'Front corner radius (larger than wand)'),
    ('front_t', '38 mm', 'mm', 'Depth of the front part (the speaker must fit)'),
    ('fenster_z', '4 mm', 'mm', 'Image centre above the front centre'),
    ('lippe', '3 mm', 'mm', 'Material in front of the glass'),
    ('fase_innen', '3 mm', 'mm', 'Window bevel per side (at most lippe: 45 degrees when printing)'),
    ('fenster_luft', '0.5 mm', 'mm', 'Window larger than the image, per side'),
    ('fenster_r', '3 mm', 'mm', 'Window corner radius on the glass side'),
    ('glas_spiel', '0.2 mm', 'mm', 'Glass pocket larger than the glass, per side (test print: fits)'),
    ('rand_w', '1.6 mm', 'mm', 'Wall of the glass pocket'),
    # Display brackets and bosses
    ('hl_b', '8 mm', 'mm', 'Width of arms and cross bar'),
    ('hl_t', '3.5 mm', 'mm', 'Bracket thickness'),
    ('topf_d', 'hs_d + 0.4 mm', 'mm', 'Recess over the standoff'),
    ('topf_t', '1.5 mm', 'mm', 'Recess depth'),
    ('stift_d', '1.5 mm', 'mm', 'Centring pin in the standoff'),
    ('stift_l', '2.5 mm', 'mm', 'Centring pin length from the bottom of the recess'),
    ('schraube_d', '3.4 mm', 'mm', 'M3 clearance hole'),
    ('dom_d', '8 mm', 'mm', 'Boss diameter for the brackets'),
    ('dom_xl', '18 mm', 'mm', 'Bosses left of the image centre'),
    ('dom_xr', '22 mm', 'mm', 'Bosses right of the image centre'),
    ('dom_z', '31.5 mm', 'mm', 'Bosses above and below the image centre (outside the glass)'),
    ('rippe_b', '6 mm', 'mm', 'Rib from boss to wall'),
    ('einpress_d', '4 mm', 'mm', 'Hole for M3 heat-set insert (test print: fits)'),
    ('einpress_t', '8 mm', 'mm', 'Insert hole depth (room for M3 x 10 everywhere)'),
    ('vorspannung', '0.1 mm', 'mm', 'Bosses shorter, the bracket presses the glass (0 to 0.2)'),
    ('tiefe_hs', 'lippe + pl_hinten + hs_h', 'mm', 'Top of the standoffs from the visible face'),
    ('tiefe_hl', 'tiefe_hs - topf_t', 'mm', 'Front of the bracket'),
    ('tiefe_dom', 'tiefe_hl - vorspannung', 'mm', 'Top of the bosses'),
    # Front to back connection
    ('vb_d', '8 mm', 'mm', 'Connection boss diameter'),
    ('vb_ein', '0.5 mm', 'mm', 'Connection boss reaches into the wall'),
    ('vb_x_oben', 'front_b/2 - wand - vb_d/2 + vb_ein', 'mm', 'Upper connection bosses in the corners'),
    ('vb_z_oben', 'front_h/2 - fenster_z - wand - vb_d/2 + vb_ein', 'mm', 'Height of the upper connection bosses'),
    ('vb_x_unten', '25.5 mm', 'mm', 'Lower connection bosses (clear of speaker bracket and ribs)'),
    ('vb_z_unten', 'front_h/2 + fenster_z - wand - vb_d/2 + vb_ein', 'mm', 'Lower connection bosses below the image centre'),
    ('vb_l', '5 mm', 'mm', 'Boss length in the back part (screw M3 x 10)'),
    ('senk_d', '6.2 mm', 'mm', 'Hole for the screw head from behind'),
    ('huelse_d', 'senk_d + 2*1.2 mm', 'mm', 'Sleeve around the head hole, closes the case towards the inside'),
    # Back
    ('heck_t', '34 mm', 'mm', 'Length of the tapered back'),
    ('heck_b', '66 mm', 'mm', 'Width at the end'),
    ('heck_h', '58 mm', 'mm', 'Height at the end'),
    ('heck_r', '5 mm', 'mm', 'Corner radius at the end'),
    ('heck_dz', '6 mm', 'mm', 'End shifted upwards'),
    ('heck_absatz', '0 mm', 'mm', 'Back smaller than the front per side (0 = flush)'),
    ('heck_kragen', 'vb_l + 1 mm', 'mm', 'Straight collar before the taper (min. vb_l, or the head holes cut the edge)'),
    ('lu_n', '9', '', 'Number of vent slots on top'),
    ('lu_p', '5 mm', 'mm', 'Vent slot pitch'),
    ('lu_w', '2 mm', 'mm', 'Vent slot width'),
    ('lu_y0', 'front_t + 6 mm', 'mm', 'Start of the vent slots'),
    ('lu_l', 'heck_t - 14 mm', 'mm', 'Vent slot length'),
    # Speaker (left, sound towards the side wall)
    ('ls_b', '15 mm', 'mm', 'Speaker depth (towards the side wall)'),
    ('ls_t', '30 mm', 'mm', 'Speaker length towards the back'),
    ('ls_h', '27 mm', 'mm', 'Speaker box height'),
    ('ls_laschen', '44 mm', 'mm', 'Speaker height including tabs'),
    ('ls_y', 'lippe + glas_t', 'mm', 'Front edge of the speaker (behind the glass pocket)'),
    ('ls_z', '-10 mm', 'mm', 'Speaker centre relative to the image centre'),
    ('ls_x', '-(front_b/2) + wand + ls_b/2', 'mm', 'Speaker centre in x'),
    ('pf_d', '7 mm', 'mm', 'Posts for the speaker bracket'),
    ('pf_abstand', 'ls_laschen/2 + pf_d/2 + 0.5 mm', 'mm', 'Posts above and below the speaker centre'),
    ('au_b', '8 mm', 'mm', 'Rest in front of the speaker, width'),
    ('au_h', '16 mm', 'mm', 'Rest in front of the speaker, height'),
    ('lb_b', '8 mm', 'mm', 'Speaker bracket width'),
    ('lb_t', '3 mm', 'mm', 'Speaker bracket thickness'),
    ('lb_lippe', '1.6 mm', 'mm', 'Lip on the bracket next to the speaker, thickness'),
    ('lb_lippe_l', '5 mm', 'mm', 'Lip, length towards the front'),
    ('lb_lippe_h', '20 mm', 'mm', 'Lip, height'),
    ('lb_aus_l', '20 mm', 'mm', 'Notch in the bracket for the speaker cable, length'),
    ('lb_aus_t', '8 mm', 'mm', 'Notch, depth from the outer edge'),
    ('lb_aus_r', '2 mm', 'mm', 'Notch, corner radius'),
    ('gl_n', '7', '', 'Number of slots in the speaker grille'),
    ('gl_p', '3.2 mm', 'mm', 'Grille slot pitch'),
    ('gl_w', '1.6 mm', 'mm', 'Grille slot width'),
    ('gl_l', '24 mm', 'mm', 'Grille slot length (towards the back)'),
    # Amplifier MAX98357A: in the back part at the rear wall, slid into two rails from above,
    # standing on the USB holder block (the floor of the front stays free for the stand)
    ('amp_b', '18 mm', 'mm', 'Amplifier width (x)'),
    ('amp_l', '19 mm', 'mm', 'Amplifier length (slide-in direction, downwards)'),
    ('amp_x', '0 mm', 'mm', 'Amplifier centre in x'),
    ('amp_pcb_t', '1.6 mm', 'mm', 'Amplifier PCB thickness'),
    ('amp_abst', '2.5 mm', 'mm', 'PCB distance to the rear wall (solder joints)'),
    ('amp_nut', '1.2 mm', 'mm', 'PCB edge depth in the groove'),
    ('sch_t', '1.6 mm', 'mm', 'Rail wall behind the groove'),
    ('sch_lippe', '1.2 mm', 'mm', 'Lip in front of the PCB'),
    # USB-C socket of the extension cable (measured 11 x 5.5 x 24), in the rear wall
    ('usb_b', '11 mm', 'mm', 'Socket width'),
    ('usb_h', '5.5 mm', 'mm', 'Socket height'),
    ('usb_l', '24 mm', 'mm', 'Socket length up to the cable'),
    ('usb_r', '2.5 mm', 'mm', 'Socket corner radius (estimated)'),
    ('usb_spiel', '0.15 mm', 'mm', 'Socket clearance per side'),
    ('usb_mund_b', '9.2 mm', 'mm', 'Opening in the rear wall for the plug, width'),
    ('usb_mund_h', '3.6 mm', 'mm', 'Opening height'),
    ('usb_mund_r', '1.6 mm', 'mm', 'Opening corner radius'),
    ('usb_lippe', '0.6 mm', 'mm', 'Rim in front of the socket, holds it when unplugging (the plug goes in this much less)'),
    ('usb_x', '0 mm', 'mm', 'Socket centre in x'),
    ('usb_z', '-20 mm', 'mm', 'Socket centre in z (bottom of the rear wall)'),
    ('usb_wand', '2 mm', 'mm', 'Wall of the holder block around the socket'),
    ('usb_vorsp', '0.1 mm', 'mm', 'Socket protrudes this much, the clamp presses it'),
    ('usb_sx', 'usb_b/2 + usb_spiel + einpress_d/2 + 2 mm', 'mm', 'Inserts next to the socket'),
    ('usb_blk_b', '2*usb_sx + einpress_d + 4 mm', 'mm', 'Width of holder block and clamp'),
    ('usb_blk_h', 'usb_h + 2*usb_spiel + 2*usb_wand', 'mm', 'Height of holder block and clamp'),
    ('usb_vorne', 'front_t + heck_t - usb_lippe - usb_l', 'mm', 'Inner end of the socket'),
    ('usb_y0', 'usb_vorne + usb_vorsp', 'mm', 'Front of the holder block (inserts from the front)'),
    ('kl_t', '3 mm', 'mm', 'USB clamp thickness'),
    ('kl_kabel_b', '9 mm', 'mm', 'Slot in the clamp for the ribbon cable, width'),
    ('kl_kabel_o', '1 mm', 'mm', 'Slot reaches this far past the socket centre (open at the bottom)'),
    # Stand: neck with wedge (fixed tilt) and round foot in one piece, 2x M3 x 10 from below
    ('neigung', '5 deg', 'deg', 'Backward tilt (wedge in the neck)'),
    ('fuss_y', '26 mm', 'mm', 'Stand axis behind the visible face (flat floor up to front_t + heck_kragen)'),
    ('fuss_d', '64 mm', 'mm', 'Foot diameter'),
    ('fuss_h', '7 mm', 'mm', 'Foot height'),
    ('fuss_fase', '2.5 mm', 'mm', 'Chamfer on top of the foot'),
    ('hals_d', '34 mm', 'mm', 'Neck diameter'),
    ('hals_h', '10 mm', 'mm', 'Neck height at the axis'),
    ('hals_sx', '8 mm', 'mm', 'Stand screws (M3 x 10) left and right of the centre (ribs clear of the LED)'),
    ('hals_sy', '21 mm', 'mm', 'Stand screws behind the visible face'),
    ('kopf_sitz', '4 mm', 'mm', 'Screw head seat below the case floor (M3 x 10 engages 6 mm)'),
    ('fuss_rippe_h', '7 mm', 'mm', 'Ribs inside on the floor for the stand inserts'),
    # Control strip below the screen (decorative): logo and stripe as an inlay in a
    # second colour, a real LED, button and knobs as plug-in parts in blind holes
    ('bed_z', '-35.5 mm', 'mm', 'Centre of the control strip below the image'),
    ('logo_x', '-27 mm', 'mm', 'Logo centre'),
    ('logo_h', '7 mm', 'mm', 'Logo text height'),
    ('logo_t', '0.6 mm', 'mm', 'Inlay depth (logo, stripe) for multi-colour printing'),
    ('str_z', '-28.5 mm', 'mm', 'Decorative stripe below the window'),
    ('str_b', '1 mm', 'mm', 'Stripe width'),
    ('str_l', '84 mm', 'mm', 'Stripe length'),
    ('led_x', '15.5 mm', 'mm', 'LED (collar clear between foot rib and boss rib)'),
    ('led_d', '5.1 mm', 'mm', 'Hole for a 5 mm LED, inserted from the inside'),
    ('ta_x', '23.5 mm', 'mm', 'Button centre'),
    ('ta_b', '8 mm', 'mm', 'Button width'),
    ('ta_h', '5 mm', 'mm', 'Button height'),
    ('ta_t', '2.5 mm', 'mm', 'Button protrudes'),
    ('kn_x1', '32 mm', 'mm', 'Knob 1 centre'),
    ('kn_x2', '40.5 mm', 'mm', 'Knob 2 centre'),
    ('kn_d', '7 mm', 'mm', 'Knob diameter'),
    ('kn_h', '4 mm', 'mm', 'Knob protrudes'),
    ('zap_loch', '3 mm', 'mm', 'Blind hole for the pegs of button and knobs'),
    ('zap_t', '2.4 mm', 'mm', 'Blind hole depth (the front is lippe thick)'),
    ('zap_d', '2.8 mm', 'mm', 'Peg on button and knob (glue or press in)'),
]

LOGO = 'JC-1'
LOGO_FONT = 'Bahnschrift'

app = adsk.core.Application.get()
design = None
JITTER = 0


def ev(expr):
    # evaluate an expression in mm
    return design.unitsManager.evaluateExpression(expr, 'mm') * 10


class Sk:
    # sketch on a plane parallel to XZ, XY or YZ.
    # a, b are the model axes of the plane: XZ (x, z), XY (x, y), YZ (y, z).
    def __init__(self, comp, plane, kind, name):
        self.s = comp.sketches.add(plane)
        self.s.name = name
        self.kind = kind
        self.o = self.s.originPoint
        self.gc = self.s.geometricConstraints
        self.dims = self.s.sketchDimensions
        self.lines = self.s.sketchCurves.sketchLines

    def p(self, a, b):
        # offset the start position slightly: exactly aligned points create
        # over-constraints, the dimensions pull them into place afterwards
        global JITTER
        JITTER = (JITTER + 1) % 40
        a, b = (a + 0.011 * JITTER + 0.003) / 10, (b + 0.007 * JITTER + 0.002) / 10
        if self.kind == 'XZ':
            return P3(a, -b, 0)
        if self.kind == 'XY':
            return P3(a, b, 0)
        return P3(-b, a, 0)  # YZ

    def a_is_x(self):
        return self.kind != 'YZ'

    def dim(self, p1, p2, horiz, expr):
        g1, g2 = p1.geometry, p2.geometry
        tp = P3((g1.x + g2.x) / 2 + 0.3, (g1.y + g2.y) / 2 + 0.3, 0)
        ori = (adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation if horiz
               else adsk.fusion.DimensionOrientations.VerticalDimensionOrientation)
        d = self.dims.addDistanceDimension(p1, p2, ori, tp)
        d.parameter.expression = expr

    def place(self, pt, a_expr, b_expr):
        for expr, is_a in ((a_expr, True), (b_expr, False)):
            horiz = (is_a == self.a_is_x())  # this model axis lies on the sketch x axis
            if abs(ev(expr)) < 1e-6:
                if horiz:
                    self.gc.addVerticalPoints(pt, self.o)
                else:
                    self.gc.addHorizontalPoints(pt, self.o)
            else:
                self.dim(self.o, pt, horiz, 'abs(' + expr + ')')

    def _rect_lines(self, a, b, w, h):
        A, B, W, H = ev(a), ev(b), ev(w), ev(h)
        ls = self.lines.addTwoPointRectangle(self.p(A - W / 2, B - H / 2), self.p(A + W / 2, B + H / 2))
        L = [ls.item(i) for i in range(4)]
        # add horizontal and vertical constraints unless the API already did
        for l in L:
            typen = [c.objectType for c in l.geometricConstraints]
            if any('Horizontal' in t or 'Vertical' in t for t in typen):
                continue
            g1, g2 = l.startSketchPoint.geometry, l.endSketchPoint.geometry
            if abs(g1.x - g2.x) < abs(g1.y - g2.y):
                self.gc.addVertical(l)
            else:
                self.gc.addHorizontal(l)
        return L, A, B

    def _size(self, L, w, h):
        vert = [l for l in L if abs(l.startSketchPoint.geometry.x - l.endSketchPoint.geometry.x) < 1e-9]
        horz = [l for l in L if l not in vert]
        sw, sh = (w, h) if self.a_is_x() else (h, w)
        self.dim(vert[0].startSketchPoint, vert[1].startSketchPoint, True, sw)
        self.dim(horz[0].startSketchPoint, horz[1].startSketchPoint, False, sh)

    def rect(self, a, b, w, h):
        L, A, B = self._rect_lines(a, b, w, h)
        self._size(L, w, h)
        # collect all corner points (the line order is not always sequential)
        pts = []
        for l in L:
            for q in (l.startSketchPoint, l.endSketchPoint):
                if not any(q == r for r in pts):
                    pts.append(q)
        # opposite corners: largest distance
        best = None
        for i in range(4):
            for j in range(i + 1, 4):
                d = pts[i].geometry.distanceTo(pts[j].geometry)
                if best is None or d > best[0]:
                    best = (d, pts[i], pts[j])
        diag = self.lines.addByTwoPoints(best[1], best[2])
        diag.isConstruction = True
        m = self.s.sketchPoints.add(self.p(A, B))
        self.gc.addMidPoint(m, diag)
        self.place(m, a, b)

    def rrect(self, a, b, w, h, r):
        L, A, B = self._rect_lines(a, b, w, h)
        R = ev(r) / 10
        arcs = []
        for i in range(4):
            l1, l2 = L[i], L[(i + 1) % 4]
            best = None
            for p1 in (l1.startSketchPoint, l1.endSketchPoint):
                for p2 in (l2.startSketchPoint, l2.endSketchPoint):
                    d = p1.geometry.distanceTo(p2.geometry)
                    if best is None or d < best[0]:
                        best = (d, p1.geometry, p2.geometry)
            arcs.append(self.s.sketchCurves.sketchArcs.addFillet(l1, best[1], l2, best[2], R))
        for k in range(1, 4):
            self.gc.addEqual(arcs[0], arcs[k])
        c = arcs[0].centerSketchPoint.geometry
        rd = self.dims.addRadialDimension(arcs[0], P3(c.x + 0.2, c.y + 0.2, 0))
        rd.parameter.expression = r
        self._size(L, w, h)
        diag = self.lines.addByTwoPoints(arcs[0].centerSketchPoint, arcs[2].centerSketchPoint)
        diag.isConstruction = True
        m = self.s.sketchPoints.add(self.p(A, B))
        self.gc.addMidPoint(m, diag)
        self.place(m, a, b)

    def circle(self, a, b, d):
        A, B, D = ev(a), ev(b), ev(d)
        c = self.s.sketchCurves.sketchCircles.addByCenterRadius(self.p(A, B), D / 20)
        g = c.centerSketchPoint.geometry
        dd = self.dims.addDiameterDimension(c, P3(g.x + D / 20, g.y + D / 20, 0))
        dd.parameter.expression = d
        self.place(c.centerSketchPoint, a, b)

    def profiles(self):
        return [self.s.profiles.item(i) for i in range(self.s.profiles.count)]


def plane(comp, kind, offset, name):
    base = {'XZ': comp.xZConstructionPlane, 'XY': comp.xYConstructionPlane,
            'YZ': comp.yZConstructionPlane}[kind]
    pi = comp.constructionPlanes.createInput()
    pi.setByOffset(base, VI(offset))
    cp = comp.constructionPlanes.add(pi)
    cp.name = name
    return cp


def sk_on(comp, kind, offset, name):
    if abs(ev(offset)) < 1e-9:
        pl = {'XZ': comp.xZConstructionPlane, 'XY': comp.xYConstructionPlane,
              'YZ': comp.yZConstructionPlane}[kind]
    else:
        pl = plane(comp, kind, offset, 'Ebene_' + name)
    return Sk(comp, pl, kind, name)


def coll(items):
    c = adsk.core.ObjectCollection.create()
    for i in items:
        c.add(i)
    return c


OP_NEW = adsk.fusion.FeatureOperations.NewBodyFeatureOperation
OP_JOIN = adsk.fusion.FeatureOperations.JoinFeatureOperation
OP_CUT = adsk.fusion.FeatureOperations.CutFeatureOperation
OP_INT = adsk.fusion.FeatureOperations.IntersectFeatureOperation


def ext(comp, profs, dist, op, name, neg=False, body=None):
    inp = comp.features.extrudeFeatures.createInput(coll(profs), op)
    d = adsk.fusion.DistanceExtentDefinition.create(VI(dist))
    dirn = (adsk.fusion.ExtentDirections.NegativeExtentDirection if neg
            else adsk.fusion.ExtentDirections.PositiveExtentDirection)
    inp.setOneSideExtent(d, dirn)
    if body is not None:
        inp.participantBodies = [body]
    f = comp.features.extrudeFeatures.add(inp)
    f.name = name
    return f


def face_y(body, y_mm, sign):
    # largest planar face at y with normal +y (sign 1) or -y (sign -1)
    best = None
    for f in body.faces:
        if f.geometry.surfaceType != adsk.core.SurfaceTypes.PlaneSurfaceType:
            continue
        ok, n = f.evaluator.getNormalAtPoint(f.pointOnFace)
        if abs(n.y - sign) > 1e-6 or abs(f.pointOnFace.y * 10 - y_mm) > 1e-3:
            continue
        if best is None or f.area > best.area:
            best = f
    return best


def fase_bett(comp, body, y_mm, sign, name):
    f = face_y(body, y_mm, sign)
    edges = []
    for lp in f.loops:
        if lp.isOuter:
            edges = [e for e in lp.edges]
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(coll(edges), VI('fase_unten'), False)
    ch = comp.features.chamferFeatures.add(ci)
    ch.name = name


def muster(comp, feat, axis, n, p, name):
    pi = comp.features.rectangularPatternFeatures.createInput(
        coll([feat]), axis, VI(n), VI(p),
        adsk.fusion.PatternDistanceType.SpacingPatternDistanceType)
    pf = comp.features.rectangularPatternFeatures.add(pi)
    pf.name = name


def neue_komponente(name):
    occ = design.rootComponent.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    occ.component.name = name
    return occ


def body(comp, name):
    return comp.bRepBodies.itemByName(name)


def baue_front(comp):
    s = sk_on(comp, 'XZ', '0 mm', 'Front_Umriss')
    s.rrect('0 mm', '-fenster_z', 'front_b', 'front_h', 'front_r')
    f = ext(comp, s.profiles(), 'front_t', OP_NEW, 'Front_Block')
    f.bodies.item(0).name = 'Front'
    b = body(comp, 'Front')

    s = sk_on(comp, 'XZ', 'lippe', 'Front_Innenraum')
    s.rrect('0 mm', '-fenster_z', 'front_b - 2*wand', 'front_h - 2*wand', 'front_r - wand')
    ext(comp, s.profiles(), 'front_t - lippe + 1 mm', OP_CUT, 'Front_Hohlraum', body=b)

    # window with bevelled edge: loft from the visible face to the glass side
    s1 = sk_on(comp, 'XZ', '0 mm', 'Fenster_vorne')
    s1.rrect('0 mm', '0 mm', 'va_b + 2*fenster_luft + 2*fase_innen', 'va_h + 2*fenster_luft + 2*fase_innen',
             'fenster_r + fase_innen')
    s2 = sk_on(comp, 'XZ', 'lippe', 'Fenster_hinten')
    s2.rrect('0 mm', '0 mm', 'va_b + 2*fenster_luft', 'va_h + 2*fenster_luft', 'fenster_r')
    li = comp.features.loftFeatures.createInput(OP_CUT)
    li.loftSections.add(s1.profiles()[0])
    li.loftSections.add(s2.profiles()[0])
    li.participantBodies = [b]
    lf = comp.features.loftFeatures.add(li)
    lf.name = 'Fenster'

    # glass pocket
    s = sk_on(comp, 'XZ', 'lippe', 'Glastasche')
    s.rrect('cg_x', '0 mm', 'cg_b + 2*glas_spiel + 2*rand_w', 'cg_h + 2*glas_spiel + 2*rand_w', 'cg_r + rand_w')
    s.rrect('cg_x', '0 mm', 'cg_b + 2*glas_spiel', 'cg_h + 2*glas_spiel', 'cg_r + glas_spiel')
    ring = [p for p in s.profiles() if p.profileLoops.count == 2]
    ext(comp, ring, 'glas_t', OP_JOIN, 'Glastasche', body=b)

    # bosses for the brackets, with a rib to the wall
    s = sk_on(comp, 'XZ', 'lippe', 'Dome_Display')
    for x in ('-dom_xl', 'dom_xr'):
        s.circle(x, 'dom_z', 'dom_d')
        s.circle(x, '-dom_z', 'dom_d')
        s.rect(x, '(dom_z + front_h/2 - fenster_z - wand + 0.5 mm)/2', 'rippe_b',
               'front_h/2 - fenster_z - wand + 0.5 mm - dom_z')
        s.rect(x, '-(dom_z + front_h/2 + fenster_z - wand + 0.5 mm)/2', 'rippe_b',
               'front_h/2 + fenster_z - wand + 0.5 mm - dom_z')
    ext(comp, s.profiles(), 'tiefe_dom - lippe', OP_JOIN, 'Dome_Display', body=b)
    s = sk_on(comp, 'XZ', 'tiefe_dom', 'Einpress_Display')
    for x in ('-dom_xl', 'dom_xr'):
        for z in ('dom_z', '-dom_z'):
            s.circle(x, z, 'einpress_d')
    ext(comp, s.profiles(), 'einpress_t', OP_CUT, 'Einpress_Display', neg=True, body=b)

    # connection bosses to the back
    s = sk_on(comp, 'XZ', 'lippe', 'Dome_Verbindung')
    for x, z in (('-vb_x_oben', 'vb_z_oben'), ('vb_x_oben', 'vb_z_oben'),
                 ('-vb_x_unten', '-vb_z_unten'), ('vb_x_unten', '-vb_z_unten')):
        s.circle(x, z, 'vb_d')
    ext(comp, s.profiles(), 'front_t - lippe', OP_JOIN, 'Dome_Verbindung', body=b)
    s = sk_on(comp, 'XZ', 'front_t', 'Einpress_Verbindung')
    for x, z in (('-vb_x_oben', 'vb_z_oben'), ('vb_x_oben', 'vb_z_oben'),
                 ('-vb_x_unten', '-vb_z_unten'), ('vb_x_unten', '-vb_z_unten')):
        s.circle(x, z, 'einpress_d')
    ext(comp, s.profiles(), 'einpress_t', OP_CUT, 'Einpress_Verbindung', neg=True, body=b)

    # speaker: rest at the front, two posts for the bracket
    s = sk_on(comp, 'XZ', 'lippe', 'LS_Auflage')
    s.rect('ls_x', 'ls_z', 'au_b', 'au_h')
    ext(comp, s.profiles(), 'ls_y - lippe', OP_JOIN, 'LS_Auflage', body=b)
    s = sk_on(comp, 'XZ', 'lippe', 'LS_Pfosten')
    s.circle('ls_x', 'ls_z + pf_abstand', 'pf_d')
    s.circle('ls_x', 'ls_z - pf_abstand', 'pf_d')
    ext(comp, s.profiles(), 'ls_y + ls_t - lippe', OP_JOIN, 'LS_Pfosten', body=b)
    s = sk_on(comp, 'XZ', 'ls_y + ls_t', 'Einpress_LS')
    s.circle('ls_x', 'ls_z + pf_abstand', 'einpress_d')
    s.circle('ls_x', 'ls_z - pf_abstand', 'einpress_d')
    ext(comp, s.profiles(), 'einpress_t', OP_CUT, 'Einpress_LS', neg=True, body=b)

    # speaker grille in the left side wall
    s = sk_on(comp, 'YZ', '-(front_b/2) - 1 mm', 'LS_Gitter')
    s.rect('ls_y + ls_t/2', 'ls_z - (gl_n - 1)/2*gl_p', 'gl_l', 'gl_w')
    g = ext(comp, s.profiles(), 'wand + 1.2 mm', OP_CUT, 'LS_Gitter', body=b)
    muster(comp, g, comp.zConstructionAxis, 'gl_n', 'gl_p', 'LS_Gitter_Muster')

    # ribs on the floor for the stand inserts (pressed in from outside)
    s = sk_on(comp, 'XZ', 'lippe', 'Fuss_Rippen')
    for x in ('-hals_sx', 'hals_sx'):
        s.rect(x, '-(front_h/2 + fenster_z) + wand - 0.5 mm + (fuss_rippe_h + 0.5 mm)/2', 'dom_d',
               'fuss_rippe_h + 0.5 mm')
    ext(comp, s.profiles(), 'hals_sy + dom_d/2 - lippe', OP_JOIN, 'Fuss_Rippen', body=b)
    s = sk_on(comp, 'XY', '-(front_h/2 + fenster_z)', 'Einpress_Hals')
    for x in ('-hals_sx', 'hals_sx'):
        s.circle(x, 'hals_sy', 'einpress_d')
    ext(comp, s.profiles(), 'einpress_t', OP_CUT, 'Einpress_Hals', body=b)

    baue_blende(comp, b)
    fase_bett(comp, b, 0, -1, 'Front_Fase_unten')


def logo_skizzen(comp):
    # logo text and stripe; the same sketches in Front (cut-out) and Logo (inlay)
    sk = comp.sketches.add(comp.xZConstructionPlane)
    sk.name = 'Logo_Text'
    lx, lz, lh = ev('logo_x') / 10, ev('bed_z') / 10, ev('logo_h') / 10
    ti = sk.sketchTexts.createInput2(LOGO, lh)
    ti.fontName = LOGO_FONT
    ti.textStyle = adsk.fusion.TextStyles.TextStyleBold
    # sketch XZ: sketch y = -z, hence the box around (logo_x, -bed_z)
    ti.setAsMultiLine(P3(lx - 2.5, -lz - lh, 0), P3(lx + 2.5, -lz + lh, 0),
                      adsk.core.HorizontalAlignments.CenterHorizontalAlignment,
                      adsk.core.VerticalAlignments.MiddleVerticalAlignment, 0)
    st = sk.sketchTexts.add(ti)
    # readable from the front: otherwise the text is upside down in this sketch
    st.isVerticalFlip = True
    # fix the text box (position follows logo_x and bed_z only on rebuild)
    for c in sk.sketchCurves:
        if not c.isFullyConstrained:
            c.isFixed = True
    s = sk_on(comp, 'XZ', '0 mm', 'Zierstreifen')
    s.rect('0 mm', 'str_z', 'str_l', 'str_b')
    return [st] + s.profiles()


def baue_blende(comp, b):
    # cut-out for the inlay (component Logo, second colour)
    ext(comp, logo_skizzen(comp), 'logo_t', OP_CUT, 'Logo_Aussparung', body=b)

    # blind holes for button and knobs, through hole for the LED
    s = sk_on(comp, 'XZ', '0 mm', 'Bedien_Zapfen')
    for x in ('ta_x', 'kn_x1', 'kn_x2'):
        s.circle(x, 'bed_z', 'zap_loch')
    ext(comp, s.profiles(), 'zap_t', OP_CUT, 'Bedien_Zapfen', body=b)
    s = sk_on(comp, 'XZ', '0 mm', 'LED_Loch')
    s.circle('led_x', 'bed_z', 'led_d')
    ext(comp, s.profiles(), 'lippe + 1 mm', OP_CUT, 'LED_Loch', body=b)


def baue_logo(comp):
    f = ext(comp, logo_skizzen(comp), 'logo_t', OP_NEW, 'Logo')
    for i in range(f.bodies.count):
        f.bodies.item(i).name = 'Logo_%d' % (i + 1)


def baue_taster(comp):
    s = sk_on(comp, 'XZ', '0 mm', 'Taster')
    s.rrect('ta_x', 'bed_z', 'ta_b', 'ta_h', '1 mm')
    f = ext(comp, s.profiles(), 'ta_t', OP_NEW, 'Taster', neg=True)
    f.bodies.item(0).name = 'Taster'
    b = body(comp, 'Taster')
    s = sk_on(comp, 'XZ', '0 mm', 'Taster_Zapfen')
    s.circle('ta_x', 'bed_z', 'zap_d')
    ext(comp, s.profiles(), 'zap_t - 0.3 mm', OP_JOIN, 'Taster_Zapfen', body=b)
    fase_bett(comp, b, ev('-ta_t'), -1, 'Taster_Fase_unten')


def baue_knopf(comp, x):
    nm = comp.name
    s = sk_on(comp, 'XZ', '0 mm', nm)
    s.circle(x, 'bed_z', 'kn_d')
    f = ext(comp, s.profiles(), 'kn_h', OP_NEW, nm, neg=True)
    f.bodies.item(0).name = nm
    b = body(comp, nm)
    s = sk_on(comp, 'XZ', '0 mm', nm + '_Zapfen')
    s.circle(x, 'bed_z', 'zap_d')
    ext(comp, s.profiles(), 'zap_t - 0.3 mm', OP_JOIN, nm + '_Zapfen', body=b)
    # pointer line from the centre upwards
    s = sk_on(comp, 'XZ', '-kn_h', nm + '_Zeiger')
    s.rect(x, 'bed_z + kn_d/4 + 0.5 mm', '0.8 mm', 'kn_d/2 + 1 mm')
    ext(comp, s.profiles(), '0.6 mm', OP_CUT, nm + '_Zeiger', body=b)
    fase_bett(comp, b, ev('-kn_h'), -1, nm + '_Fase_unten')


def baue_rueckteil(comp):
    # connection bosses as continuous sleeves from the joint to the outer wall (no step),
    # first as separate bodies, later trimmed to the outer shape
    s = sk_on(comp, 'XZ', 'front_t', 'Rueck_Dome')
    for x, z in (('-vb_x_oben', 'vb_z_oben'), ('vb_x_oben', 'vb_z_oben'),
                 ('-vb_x_unten', '-vb_z_unten'), ('vb_x_unten', '-vb_z_unten')):
        s.circle(x, z, 'huelse_d')
    df = ext(comp, s.profiles(), 'heck_t', OP_NEW, 'Rueck_Dome')
    dome = [df.bodies.item(i) for i in range(df.bodies.count)]

    # straight collar like the front, then the taper: flush joint, head holes fully in the collar
    s = sk_on(comp, 'XZ', 'front_t', 'Rueck_Kragen')
    s.rrect('0 mm', '-fenster_z', 'front_b - 2*heck_absatz', 'front_h - 2*heck_absatz', 'front_r - heck_absatz')
    kf = ext(comp, s.profiles(), 'heck_kragen', OP_NEW, 'Rueck_Kragen')
    kf.bodies.item(0).name = 'Rueckteil'
    b = body(comp, 'Rueckteil')
    s1 = sk_on(comp, 'XZ', 'front_t + heck_kragen', 'Rueck_vorne')
    s1.rrect('0 mm', '-fenster_z', 'front_b - 2*heck_absatz', 'front_h - 2*heck_absatz', 'front_r - heck_absatz')
    s2 = sk_on(comp, 'XZ', 'front_t + heck_t', 'Rueck_hinten')
    s2.rrect('0 mm', 'heck_dz - fenster_z', 'heck_b', 'heck_h', 'heck_r')
    li = comp.features.loftFeatures.createInput(OP_NEW)
    li.loftSections.add(s1.profiles()[0])
    li.loftSections.add(s2.profiles()[0])
    lf = comp.features.loftFeatures.add(li)
    lf.name = 'Rueck_Form'
    ci = comp.features.combineFeatures.createInput(b, coll([lf.bodies.item(0)]))
    ci.operation = OP_JOIN
    comp.features.combineFeatures.add(ci).name = 'Rueck_Kragen_Schraege'

    for i, d in enumerate(dome):
        ci = comp.features.combineFeatures.createInput(d, coll([b]))
        ci.operation = OP_INT
        ci.isKeepToolBodies = True
        cf = comp.features.combineFeatures.add(ci)
        cf.name = 'Rueck_Dom_beschnitten_%d' % (i + 1)

    vorne = face_y(b, ev('front_t'), -1)
    si = comp.features.shellFeatures.createInput(coll([vorne]), False)
    si.insideThickness = VI('wand')
    sf = comp.features.shellFeatures.add(si)
    sf.name = 'Rueck_Schale'

    dome = [x for x in comp.bRepBodies if x.name != 'Rueckteil']
    ci = comp.features.combineFeatures.createInput(b, coll(dome))
    ci.operation = OP_JOIN
    cf = comp.features.combineFeatures.add(ci)
    cf.name = 'Rueck_Dome_verbinden'

    s = sk_on(comp, 'XZ', 'front_t', 'Rueck_Schraubloecher')
    for x, z in (('-vb_x_oben', 'vb_z_oben'), ('vb_x_oben', 'vb_z_oben'),
                 ('-vb_x_unten', '-vb_z_unten'), ('vb_x_unten', '-vb_z_unten')):
        s.circle(x, z, 'schraube_d')
    ext(comp, s.profiles(), 'vb_l', OP_CUT, 'Rueck_Schraubloecher', body=b)
    s = sk_on(comp, 'XZ', 'front_t + vb_l', 'Rueck_Kopfbohrung')
    for x, z in (('-vb_x_oben', 'vb_z_oben'), ('vb_x_oben', 'vb_z_oben'),
                 ('-vb_x_unten', '-vb_z_unten'), ('vb_x_unten', '-vb_z_unten')):
        s.circle(x, z, 'senk_d')
    ext(comp, s.profiles(), 'heck_t', OP_CUT, 'Rueck_Kopfbohrung', body=b)

    # vent slots on top
    s = sk_on(comp, 'XY', 'front_h/2 - fenster_z + 5 mm', 'Lueftung')
    s.rect('-(lu_n - 1)/2*lu_p', 'lu_y0 + lu_l/2', 'lu_w', 'lu_l')
    lu = ext(comp, s.profiles(), '15 mm', OP_CUT, 'Lueftung', neg=True, body=b)
    muster(comp, lu, comp.xConstructionAxis, 'lu_n', 'lu_p', 'Lueftung_Muster')

    # USB-C socket: holder block at the rear wall with a pocket almost to the outside,
    # a thin rim with an opening for the plug remains. Slide the socket in from
    # the front, inserts and screws also from the front (open side).
    s = sk_on(comp, 'XZ', 'usb_y0', 'USB_Block')
    s.rect('usb_x', 'usb_z', 'usb_blk_b', 'usb_blk_h')
    ext(comp, s.profiles(), 'front_t + heck_t - wand + 0.5 mm - usb_y0', OP_JOIN, 'USB_Block', body=b)
    s = sk_on(comp, 'XZ', 'usb_y0', 'USB_Tasche')
    s.rrect('usb_x', 'usb_z', 'usb_b + 2*usb_spiel', 'usb_h + 2*usb_spiel', 'usb_r + usb_spiel')
    ext(comp, s.profiles(), 'front_t + heck_t - usb_lippe - usb_y0', OP_CUT, 'USB_Tasche', body=b)
    s = sk_on(comp, 'XZ', 'front_t + heck_t - usb_lippe', 'USB_Oeffnung')
    s.rrect('usb_x', 'usb_z', 'usb_mund_b', 'usb_mund_h', 'usb_mund_r')
    ext(comp, s.profiles(), 'usb_lippe + 1 mm', OP_CUT, 'USB_Oeffnung', body=b)
    s = sk_on(comp, 'XZ', 'usb_y0', 'USB_Einpress')
    for sg in ('-', '+'):
        s.circle('usb_x %s usb_sx' % sg, 'usb_z', 'einpress_d')
    ext(comp, s.profiles(), 'einpress_t', OP_CUT, 'USB_Einpress', body=b)

    # amplifier: two grooved rails at the rear wall, slide the PCB in from above,
    # it stands on the USB holder block
    amp_unten = 'usb_z + usb_blk_h/2'
    sch_l = 'amp_l + 3 mm'
    sch_tief = 'amp_abst + amp_pcb_t + 2*spiel_steck + sch_lippe'
    s = sk_on(comp, 'XZ', 'front_t + heck_t - wand - (%s)' % sch_tief, 'Amp_Schienen')
    for sg in ('-', '+'):
        s.rect('amp_x %s (amp_b/2 + spiel_steck - amp_nut + (amp_nut + sch_t)/2)' % sg,
               '%s - 0.5 mm + (%s + 0.5 mm)/2' % (amp_unten, sch_l), 'amp_nut + sch_t', '%s + 0.5 mm' % sch_l)
    ext(comp, s.profiles(), '%s + 0.5 mm' % sch_tief, OP_JOIN, 'Amp_Schienen', body=b)
    s = sk_on(comp, 'XZ', 'front_t + heck_t - wand - amp_abst - amp_pcb_t - 2*spiel_steck', 'Amp_Nut')
    s.rect('amp_x', '%s + (%s + 1 mm)/2' % (amp_unten, sch_l), 'amp_b + 2*spiel_steck', '%s + 1 mm' % sch_l)
    ext(comp, s.profiles(), 'amp_pcb_t + 2*spiel_steck', OP_CUT, 'Amp_Nut', body=b)

    fase_bett(comp, b, ev('front_t + heck_t'), 1, 'Rueck_Fase_unten')


def baue_usb_klemme(comp):
    # plate in front of the holder block, 2x M3 from the front, presses the socket against the rim.
    # slot open at the bottom, the plate slides over the ribbon cable.
    y0 = 'usb_vorne - kl_t'
    s = sk_on(comp, 'XZ', y0, 'USB_Klemme')
    s.rect('usb_x', 'usb_z', 'usb_blk_b', 'usb_blk_h')
    f = ext(comp, s.profiles(), 'kl_t', OP_NEW, 'USB_Klemme')
    f.bodies.item(0).name = 'USB_Klemme'
    b = body(comp, 'USB_Klemme')
    s = sk_on(comp, 'XZ', y0, 'USB_Klemme_Schlitz')
    s.rect('usb_x', 'usb_z + kl_kabel_o - (usb_blk_h/2 + kl_kabel_o + 1 mm)/2', 'kl_kabel_b',
           'usb_blk_h/2 + kl_kabel_o + 1 mm')
    s.circle('usb_x - usb_sx', 'usb_z', 'schraube_d')
    s.circle('usb_x + usb_sx', 'usb_z', 'schraube_d')
    ext(comp, s.profiles(), 'kl_t', OP_CUT, 'USB_Klemme_Schlitz', body=b)
    fase_bett(comp, b, ev(y0), -1, 'USB_Klemme_Fase_unten')


def baue_leiste(comp, oben):
    sg = '' if oben else '-'
    nm = 'Halteleiste_oben' if oben else 'Halteleiste_unten'
    s = sk_on(comp, 'XZ', 'tiefe_hl', nm + '_Quer')
    s.rect('(hs_xr - hs_xl)/2', sg + 'dom_z', 'hs_xl + hs_xr + hl_b', 'hl_b')
    f = ext(comp, s.profiles(), 'hl_t', OP_NEW, nm + '_Quer')
    f.bodies.item(0).name = nm
    b = body(comp, nm)
    s = sk_on(comp, 'XZ', 'tiefe_hl', nm + '_Arme')
    for x in ('-hs_xl', 'hs_xr'):
        s.rect(x, sg + '(dom_z + hs_z)/2', 'hl_b', 'dom_z - hs_z + hl_b')
    ext(comp, s.profiles(), 'hl_t', OP_JOIN, nm + '_Arme', body=b)
    s = sk_on(comp, 'XZ', 'tiefe_hl', nm + '_Vertiefung')
    for x in ('-hs_xl', 'hs_xr'):
        s.circle(x, sg + 'hs_z', 'topf_d')
    ext(comp, s.profiles(), 'topf_t', OP_CUT, nm + '_Vertiefung', body=b)
    s = sk_on(comp, 'XZ', 'tiefe_hl', nm + '_Schraubloch')
    for x in ('-dom_xl', 'dom_xr'):
        s.circle(x, sg + 'dom_z', 'schraube_d')
    ext(comp, s.profiles(), 'hl_t', OP_CUT, nm + '_Schraubloch', body=b)
    s = sk_on(comp, 'XZ', 'tiefe_hs', nm + '_Stift')
    for x in ('-hs_xl', 'hs_xr'):
        s.circle(x, sg + 'hs_z', 'stift_d')
    ext(comp, s.profiles(), 'stift_l', OP_JOIN, nm + '_Stift', neg=True, body=b)
    fase_bett(comp, b, ev('tiefe_hl + hl_t'), 1, nm + '_Fase_unten')


def baue_buegel(comp):
    s = sk_on(comp, 'XZ', 'ls_y + ls_t', 'LS_Buegel')
    s.rect('ls_x - lb_b/2 + (lb_b/2 + ls_b/2 + lb_lippe)/2', 'ls_z', 'lb_b/2 + ls_b/2 + lb_lippe',
           '2*pf_abstand + lb_b')
    f = ext(comp, s.profiles(), 'lb_t', OP_NEW, 'LS_Buegel')
    f.bodies.item(0).name = 'Lautsprecherbuegel'
    b = body(comp, 'Lautsprecherbuegel')
    s = sk_on(comp, 'XZ', 'ls_y + ls_t', 'LS_Buegel_Nase')
    s.rect('ls_x + ls_b/2 + lb_lippe/2', 'ls_z', 'lb_lippe', 'lb_lippe_h')
    ext(comp, s.profiles(), 'lb_lippe_l', OP_JOIN, 'LS_Buegel_Nase', neg=True, body=b)
    s = sk_on(comp, 'XZ', 'ls_y + ls_t', 'LS_Buegel_Loecher')
    s.circle('ls_x', 'ls_z + pf_abstand', 'schraube_d')
    s.circle('ls_x', 'ls_z - pf_abstand', 'schraube_d')
    ext(comp, s.profiles(), 'lb_t', OP_CUT, 'LS_Buegel_Loecher', body=b)
    # notch at the outer edge so the bracket does not press on the speaker cable
    s = sk_on(comp, 'XZ', 'ls_y + ls_t', 'LS_Buegel_Aussparung')
    s.rect('ls_x - lb_b/2 + (lb_aus_t - 1 mm)/2', 'ls_z', 'lb_aus_t + 1 mm', 'lb_aus_l')
    ext(comp, s.profiles(), 'lb_t', OP_CUT, 'LS_Buegel_Aussparung', body=b)
    xs = (ev('ls_x - lb_b/2'), ev('ls_x - lb_b/2 + lb_aus_t'))
    zs = (ev('ls_z - lb_aus_l/2'), ev('ls_z + lb_aus_l/2'))
    kanten = []
    for e in b.edges:
        g = e.geometry
        if g.curveType != adsk.core.Curve3DTypes.Line3DCurveType:
            continue
        p1, p2 = g.startPoint, g.endPoint
        if abs(p1.x - p2.x) > 1e-6 or abs(p1.z - p2.z) > 1e-6:
            continue
        if any(abs(p1.x * 10 - x) < 1e-3 for x in xs) and any(abs(p1.z * 10 - z) < 1e-3 for z in zs):
            kanten.append(e)
    fi = comp.features.filletFeatures.createInput()
    fi.addConstantRadiusEdgeSet(coll(kanten), VI('lb_aus_r'), False)
    comp.features.filletFeatures.add(fi).name = 'LS_Buegel_Aussparung_Radien'
    fase_bett(comp, b, ev('ls_y + ls_t + lb_t'), 1, 'LS_Buegel_Fase_unten')


def fuss_ebenen(comp):
    # axis perpendicular to the table through (0, fuss_y) at the floor. Planes parallel to the table,
    # tilted by 'neigung' against the case floor. Returns planes, axis line and direction.
    boden = plane(comp, 'XY', '-(front_h/2 + fenster_z)', 'Ebene_Boden_' + comp.name)
    s = Sk(comp, boden, 'XY', 'Mittelachse_' + comp.name)
    ln = s.lines.addByTwoPoints(s.p(-10, ev('fuss_y')), s.p(10, ev('fuss_y')))
    s.gc.addHorizontal(ln)
    m = s.s.sketchPoints.add(s.p(0, ev('fuss_y')))
    s.gc.addMidPoint(m, ln)
    s.place(m, '0 mm', 'fuss_y')
    s.dim(ln.startSketchPoint, ln.endSketchPoint, True, '20 mm')
    for ang in ('neigung', '-neigung'):
        pi = comp.constructionPlanes.createInput()
        pi.setByAngle(ln, VI(ang), boden)
        tisch = comp.constructionPlanes.add(pi)
        n = tisch.geometry.normal
        up = 1 if n.z > 0 else -1
        # the table normal tilts towards the front (-y) in the case
        if n.y * up < 0:
            break
        tisch.deleteMe()
    tisch.name = 'Ebene_Tisch_' + comp.name
    sg = '-' if up > 0 else ''

    def versatz(expr, name):
        pi = comp.constructionPlanes.createInput()
        pi.setByOffset(tisch, VI(sg + '(' + expr + ')'))
        cp = comp.constructionPlanes.add(pi)
        cp.name = name
        return cp
    return {'boden': boden, 'achse': ln, 'neg': up < 0,
            'hals_unten': versatz('hals_h', 'Ebene_Hals_unten_' + comp.name),
            'fuss_unten': versatz('hals_h + fuss_h', 'Ebene_Fuss_unten_' + comp.name)}


def kreise_achse(comp, pl, achse, ds, name):
    # circles around the axis on a plane parallel to the table
    sk = comp.sketches.add(pl)
    sk.name = name
    ln = sk.project(achse).item(0)
    ln.isConstruction = True  # otherwise the line splits small circles into two profiles
    g1, g2 = ln.startSketchPoint.geometry, ln.endSketchPoint.geometry
    for d in ds:
        r = ev(d) / 20
        c = sk.sketchCurves.sketchCircles.addByCenterRadius(
            P3((g1.x + g2.x) / 2 + 0.001, (g1.y + g2.y) / 2 + 0.001, 0), r)
        sk.geometricConstraints.addMidPoint(c.centerSketchPoint, ln)
        g = c.centerSketchPoint.geometry
        sk.sketchDimensions.addDiameterDimension(c, P3(g.x + r, g.y + r, 0)).parameter.expression = d
    return sk


def kleinste(sk):
    # profile with the smallest area (innermost circle)
    ps = [sk.profiles.item(i) for i in range(sk.profiles.count)]
    return min(ps, key=lambda p: p.areaProperties().area)


def fase_kante(comp, kanten, expr, name):
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(coll(kanten), VI(expr), False)
    comp.features.chamferFeatures.add(ci).name = name


def baue_standfuss(comp):
    # neck and foot in one piece (not rotating: round, so no front and back).
    # print with the bottom of the foot on the bed.
    e = fuss_ebenen(comp)
    dirn = (adsk.fusion.ExtentDirections.NegativeExtentDirection if e['neg']
            else adsk.fusion.ExtentDirections.PositiveExtentDirection)
    sk = kreise_achse(comp, e['hals_unten'], e['achse'], ['hals_d'], 'Hals')
    inp = comp.features.extrudeFeatures.createInput(coll([sk.profiles.item(0)]), OP_NEW)
    inp.setOneSideExtent(adsk.fusion.ToEntityExtentDefinition.create(e['boden'], False), dirn)
    f = comp.features.extrudeFeatures.add(inp)
    f.name = 'Hals'
    f.bodies.item(0).name = 'Standfuss'
    b = body(comp, 'Standfuss')
    sk = kreise_achse(comp, e['fuss_unten'], e['achse'], ['fuss_d'], 'Fuss')
    ext(comp, [sk.profiles.item(0)], 'fuss_h', OP_JOIN, 'Fuss', neg=e['neg'], body=b)
    # screws M3 x 10 perpendicular to the case floor, through from below. The head
    # sits kopf_sitz below the case floor, with a long shaft below for the hex key.
    tief = 'hals_h + fuss_h + 5 mm'
    s = sk_on(comp, 'XY', '-(front_h/2 + fenster_z)', 'Standfuss_Schrauben')
    for x in ('-hals_sx', 'hals_sx'):
        s.circle(x, 'hals_sy', 'schraube_d')
    ext(comp, s.profiles(), tief, OP_CUT, 'Standfuss_Schrauben', neg=True, body=b)
    s = sk_on(comp, 'XY', '-(front_h/2 + fenster_z) - kopf_sitz', 'Standfuss_Schacht')
    for x in ('-hals_sx', 'hals_sx'):
        s.circle(x, 'hals_sy', 'senk_d')
    ext(comp, s.profiles(), tief, OP_CUT, 'Standfuss_Schacht', neg=True, body=b)
    # small chamfer on the face towards the case
    top = None
    for fc in b.faces:
        if fc.geometry.surfaceType != adsk.core.SurfaceTypes.PlaneSurfaceType:
            continue
        ok, n = fc.evaluator.getNormalAtPoint(fc.pointOnFace)
        if n.z > 0.999 and abs(fc.pointOnFace.z * 10 - ev('-(front_h/2 + fenster_z)')) < 1e-3:
            top = fc
    kanten = [k for lp in top.loops if lp.isOuter for k in lp.edges]
    fase_kante(comp, kanten, 'fase_unten', 'Hals_Fase_oben')
    # outer circular edges of the foot: the top gets the chamfer, the bottom (bed) the small one
    nt = comp.constructionPlanes.itemByName('Ebene_Tisch_' + comp.name).geometry.normal
    if e['neg']:
        nt = adsk.core.Vector3D.create(-nt.x, -nt.y, -nt.z)

    def aussen():
        k = [k for k in b.edges if k.geometry.curveType == adsk.core.Curve3DTypes.Circle3DCurveType
             and abs(k.geometry.radius * 20 - ev('fuss_d')) < 1e-3]
        k.sort(key=lambda k: k.geometry.center.x * nt.x + k.geometry.center.y * nt.y + k.geometry.center.z * nt.z)
        return k
    fase_kante(comp, [aussen()[-1]], 'fuss_fase', 'Fuss_Fase_oben')
    fase_kante(comp, [aussen()[0]], 'fase_unten', 'Fuss_Fase_unten')


def run(_context: str):
    global design
    app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
    design = adsk.fusion.Design.cast(app.activeProduct)
    design.designType = adsk.fusion.DesignTypes.ParametricDesignType
    design.designIntent = adsk.fusion.DesignIntentTypes.HybridDesignIntentType

    up = design.userParameters
    for name, expr, unit, comment in PARAMS:
        up.add(name, VI(expr), unit, comment)

    teile = [('Front', baue_front),
             ('Rueckteil', baue_rueckteil),
             ('Halteleiste_oben', lambda c: baue_leiste(c, True)),
             ('Halteleiste_unten', lambda c: baue_leiste(c, False)),
             ('Lautsprecherbuegel', baue_buegel),
             ('USB_Klemme', baue_usb_klemme),
             ('Standfuss', baue_standfuss),
             ('Logo', baue_logo),
             ('Taster', baue_taster),
             ('Drehknopf_1', lambda c: baue_knopf(c, 'kn_x1')),
             ('Drehknopf_2', lambda c: baue_knopf(c, 'kn_x2'))]
    for name, fn in teile:
        occ = neue_komponente(name)
        fn(occ.component)
        print('done:', name)

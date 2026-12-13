# Boîte SAE : Raspberry Pi 4 + SleepyBee (SLSTK2010A) + capteur ultrason (HC-SR04 / SRF04)
# Repère : intérieur de la boîte, origine coin avant-gauche du fond (x vers la droite, y vers l'arrière, z vers le haut)
import trimesh, numpy as np
from trimesh.creation import box, cylinder
U = trimesh.boolean.union; D = trimesh.boolean.difference
def B(sx, sy, sz, x0, y0, z0):            # pavé défini par son coin mini
    m = box([sx, sy, sz]); m.apply_translation([x0 + sx/2, y0 + sy/2, z0 + sz/2]); return m
def C(r, h, x, y, z0, axis='z'):
    m = cylinder(radius=r, height=h, sections=64)
    if axis == 'y': m.apply_transform(trimesh.transformations.rotation_matrix(np.pi/2, [1, 0, 0]))
    if axis == 'x': m.apply_transform(trimesh.transformations.rotation_matrix(np.pi/2, [0, 1, 0]))
    m.apply_translation([x, y, z0 + (h/2 if axis == 'z' else 0)]); return m

T, F = 2.5, 2.5                 # épaisseur parois / fond
L, W, H = 142.0, 152.0, 45.0    # intérieur

# --- SleepyBee 115 x 60 (trous Ø3 : (112,3) (112,57) (15.5,39) depuis coin bas-gauche, USB à gauche)
SB = (2.0, 27.0); SB_Z = 6.0
SB_TROUS = [(SB[0]+112, SB[1]+3), (SB[0]+112, SB[1]+57), (SB[0]+15.5, SB[1]+39)]
LCD = (SB[0]+45.5, SB[1]+36.0)              # centre approx. de l'écran LCD
# --- Raspberry Pi 4 85 x 56, tourné de 180° : USB/Ethernet à gauche, USB-C/HDMI à l'arrière, GPIO vers l'avant
PI = (3.0, 95.0); PI_Z = 5.0
PI_TROUS = [(x, y) for x in (PI[0]+23.5, PI[0]+81.5) for y in (PI[1]+3.5, PI[1]+52.5)]
# --- Capteur ultrason contre la paroi avant (transducteurs Ø16 à ±13,12 mm, PCB 45,5 x 20)
US_X, US_Z = L/2, 31.0

# ================= FOND =================
fond = B(L + 2*T, W + 2*T, F + H, -T, -T, -F)
fond = D([fond, B(L, W, H + 1, 0, 0, 0)])
add = []
for x, y in SB_TROUS: add.append(C(3.5, SB_Z, x, y, 0))
for x, y in PI_TROUS: add.append(C(3.5, PI_Z, x, y, 0))
# glissières du capteur (le PCB se glisse par le haut, appuyé dans les fentes)
for s in (-1, 1):
    xe = US_X + s*22.75
    add.append(B(4.5, 6.0, 42, xe - 3.0 if s < 0 else xe - 1.5, 7.5, 0))
fond = U([fond] + add)
cut = []
for x, y in SB_TROUS: cut.append(C(1.3, SB_Z + 1, x, y, 0.5))   # Ø2,6 vis M3 autotaraudeuse
for x, y in PI_TROUS: cut.append(C(1.25, PI_Z + 1, x, y, 0.5))  # Ø2,5 vis M2,5
for s in (-1, 1):                                                 # fentes du PCB capteur
    xe = US_X + s*22.75
    cut.append(B(1.9, 2.0, 30, xe - 1.6 if s < 0 else xe - 0.3, 9.3, US_Z - 10.5))
for s in (-1, 1): cut.append(C(8.3, T + 2, US_X + s*13.12, -T/2, US_Z, 'y'))   # trous transducteurs Ø16,6
cut.append(B(T + 2, 14, 14, -T - 1, SB[1] + 45, SB_Z - 3))        # USB mini SleepyBee (paroi gauche)
cut.append(B(T + 2, 56, 19, -T - 1, PI[1], PI_Z))                 # USB + Ethernet Pi (paroi gauche)
cut.append(B(60, T + 2, 14, PI[0] + 23, W - 1, 2))                # USB-C + 2 micro-HDMI + jack Pi (arrière)
cut.append(B(10, T + 2, 8, L - 30, W - 1, 3))                     # passe-fil arrière droit
fond = D([fond] + cut)

# ================= COUVERCLE (imprimé à plat, face extérieure en bas) =================
J = 0.3
couv = B(L + 2*T, W + 2*T, 2.5, -T, -T, 0)
levre = D([B(L - 2*J, W - 2*J, 5, J, J, 2.5), B(L - 2*J - 3.2, W - 2*J - 3.2, 6, J + 1.6, J + 1.6, 2.4)])
couv = U([couv, levre])
cut = [B(30, 32, 10, LCD[0] - 15, LCD[1] - 16, -1)]               # fenêtre écran LCD
for i in range(8):                                                # aération au-dessus du Pi
    cut.append(B(3, 40, 10, PI[0] + 15 + i*8, PI[1] + 8, -1))
couv = D([couv] + cut)
# le couvercle est modélisé posé sur la boîte ; pour l'impression on le retourne
couv_print = couv.copy(); couv_print.apply_transform(trimesh.transformations.rotation_matrix(np.pi, [1, 0, 0]))
couv_print.apply_translation(-couv_print.bounds[0])
fond_print = fond.copy(); fond_print.apply_translation(-fond_print.bounds[0])
print('fond', fond.is_watertight, fond.extents, ' couvercle', couv.is_watertight, couv.extents)
fond_print.export('out/boite_fond.stl'); couv_print.export('out/boite_couvercle.stl')

# ================= APERÇU =================
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
cartes = [(B(115, 60, 1.6, SB[0], SB[1], SB_Z), '#2a2a2a'), (B(28, 30, 2, LCD[0]-14, LCD[1]-15, SB_Z+1.6), '#b8c4b0'),
          (B(85, 56, 1.4, PI[0], PI[1], PI_Z), '#2f8f3a'), (B(21, 53, 16, PI[0]-2, PI[1]+2, PI_Z+1.4), '#bbbbbb'),
          (B(45.5, 1.6, 20, US_X-22.75, 9.5, US_Z-10), '#2050a0')]
for s in (-1, 1): cartes.append((C(8, 12, US_X+s*13.12, 3.5, US_Z, 'y'), '#cccccc'))
couv_vue = couv.copy(); couv_vue.apply_translation([0, 0, H + 12])
fig = plt.figure(figsize=(11, 5))
for k, (el, az, avec_couv) in enumerate([(28, -55, True), (55, -110, False)]):
    a = fig.add_subplot(1, 2, k+1, projection='3d')
    objs = [(fond, '#9ec9e8', .35)] + [(m, c, 1) for m, c in cartes] + ([(couv_vue, '#f2d38a', .35)] if avec_couv else [])
    for m, c, al in objs:
        a.add_collection3d(Poly3DCollection(m.triangles, facecolor=c, edgecolor='none', alpha=al))
    a.set_xlim(-10, 160); a.set_ylim(-10, 160); a.set_zlim(-5, 100); a.view_init(el, az); a.set_axis_off()
plt.tight_layout(); plt.savefig('out/apercu_boite.png', dpi=120)

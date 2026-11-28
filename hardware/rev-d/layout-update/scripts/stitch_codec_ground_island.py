"""Stitch the isolated B.Cu PGND fill beside U4 to the In1.Cu PGND plane.

Run once from the repository root with KiCad 10's Flatpak Python:
  flatpak run --command=python3 org.kicad.KiCad hardware/rev-d/layout-update/scripts/stitch_codec_ground_island.py

The other 98 mm2 B.Cu fill near U2 already contains a PGND via at (64.5, 103) mm.
"""
import pcbnew as p

path = 'hardware/rev-d/amplifier.kicad_pcb'
board = p.LoadBoard(path)
position = p.VECTOR2I(p.FromMM(58.7), p.FromMM(155.3))
old_position = p.VECTOR2I(p.FromMM(66.0), p.FromMM(153.5))
old_via = None
for item in board.GetTracks():
    if item.GetClass() != 'PCB_VIA':
        continue
    if item.GetPosition() == position:
        raise RuntimeError('A via already occupies the stitch position')
    if item.GetPosition() == old_position and item.GetNetname() == 'PGND':
        old_via = item

via = old_via if old_via is not None else p.PCB_VIA(board)
via.SetPosition(position)
via.SetWidth(p.FromMM(0.6))
via.SetDrill(p.FromMM(0.3))
via.SetViaType(p.VIATYPE_THROUGH)
via.SetLayerPair(p.F_Cu, p.B_Cu)
via.SetNet(board.FindNet('PGND'))
if old_via is None:
    board.Add(via)
p.ZONE_FILLER(board).Fill(board.Zones())
p.SaveBoard(path, board)
print('Placed one 0.6/0.3 mm through PGND via at (58.7, 155.3) mm and refilled zones')

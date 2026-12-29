# Makes the small plugin file (.esp, marked light) that a mod needs to run a script in the game: one quest that starts with the game, and the player as its alias.
#   python make_plugin.py menu  "NPC Heights" NPCHeightsMenuScript "NPC Heights.esp"               a settings page (SkyUI's Mod Configuration Menu)
#   python make_plugin.py alias "Shield Comes Off With Weapon" ShieldComesOffWithWeapon out.esp     a script on the player
import struct, sys

def word(t): return struct.pack('<H', len(t)) + t.encode()
def text(t): return t.encode() + b'\0'
def field(tag, data): return tag.encode() + struct.pack('<H', len(data)) + data
def record(tag, form, data, flags=0): return tag.encode() + struct.pack('<IIIIHH', len(data), flags, form, 0, 44, 0) + data

def plugin(kind, name, script, quest_id=None):
    form = 0x01000800; bare = ''.join(c for c in name if c.isalnum())
    quest_id = quest_id or f'zzz{bare}{"Menu" if kind == "menu" else ""}Quest'
    if kind == 'menu':
        scripts = struct.pack('<HHH', 5, 2, 1) + word(script) + b'\0' + struct.pack('<H', 1) + word('ModName') + b'\x02\x01' + word(name)
        on_player = 'SKI_PlayerLoadGameAlias'          # SkyUI's own: it tells the page that a save was loaded
    else: scripts = struct.pack('<HHH', 5, 2, 0); on_player = script
    scripts += b'\x02' + bytes(4) + struct.pack('<HHHIHHH', 1, 0, 0, form, 5, 2, 1) + word(on_player) + b'\0' + struct.pack('<H', 0)
    quest = record('QUST', form, b''.join((field('EDID', text(quest_id)), field('VMAD', scripts), field('FULL', text(name)), field('DNAM', bytes.fromhex('110100ff0000000000000000')),
        field('NEXT', b''), field('ANAM', struct.pack('<I', 1)), field('ALST', bytes(4)), field('ALID', text('PlayerRef')), field('FNAM', bytes(4)), field('ALFR', struct.pack('<I', 0x14)),
        field('VTCK', bytes(4)), field('ALED', b''))))
    head = record('TES4', 0, field('HEDR', struct.pack('<fII', 1.7, 2, 0x801)) + field('CNAM', text('DEFAULT')) + field('MAST', text('Skyrim.esm')) + field('DATA', bytes(8)), 0x200)
    return head + b'GRUP' + struct.pack('<I4sIII', len(quest) + 24, b'QUST', 0, 0, 0) + quest

if __name__ == '__main__':
    if len(sys.argv) != 5 or sys.argv[1] not in ('menu', 'alias'): sys.exit(open(__file__, encoding='utf-8').read().split('import')[0])
    open(sys.argv[4], 'wb').write(plugin(*sys.argv[1:4]))

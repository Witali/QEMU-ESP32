"""Inspect actual Xtensa ELF shot types without executing target code.

This proves only the emitted type metadata and exact header binding. A fresh
successful all-consumer SDK build and range/equivalence evidence are separate
prerequisites; this reader cannot establish their outcomes from an ELF alone.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import re

from elftools.elf.elffile import ELFFile
from elftools.dwarf.enums import ENUM_DW_ATE

SIZES = {"Original": (72, 4), "Bitfields": (68, 4), "Compact16": (64, 2)}
HEADERS = {
    "Original": "b472ca90e01ec62b555925731733c78c298cfa18af3fc7e672ba1cf818e973e8",
    "Bitfields": "d6c12e3b3abb9edd0c389aa6a2ceafdc2abb64bc1f1c8dcaa066cb6543ee21f5",
    "Compact16": "4d16aac9638277fb2527fe25dca3c9b617791826ab981ac2dcf8192bc021bdab",
}


def need(value, message):
    if not value:
        raise ValueError(message)


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def resolved_type(die):
    for _ in range(16):
        if die.tag not in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type",
                           "DW_TAG_restrict_type"):
            return die
        die = die.get_DIE_from_attribute("DW_AT_type")
    raise ValueError("Finite type chain required")


def type_bytes(die):
    die = resolved_type(die)
    size = die.attributes.get("DW_AT_byte_size")
    if size:
        return size.value
    need(die.tag == "DW_TAG_pointer_type", "Explicit nonpointer type size required")
    return die.cu["address_size"]


def definition_size(die):
    declaration = die.attributes.get("DW_AT_declaration")
    if declaration and declaration.value:
        return None
    size = die.attributes.get("DW_AT_byte_size")
    need(size is not None, "A non-declaration shot definition needs explicit size metadata")
    return size.value


def members_of(die):
    return {child.attributes["DW_AT_name"].value.decode(): child
            for child in die.iter_children()
            if child.tag == "DW_TAG_member" and "DW_AT_name" in child.attributes}


def require_float32(member):
    field_type = resolved_type(member.get_DIE_from_attribute("DW_AT_type"))
    need(type_bytes(field_type) == 4 and
         field_type.attributes["DW_AT_encoding"].value == ENUM_DW_ATE["DW_ATE_float"],
         "Actual Float32 field required")


def declaration_file(dwarf, cu, die):
    line = dwarf.line_program_for_CU(cu)
    need(line and line["version"] == 4, "Pinned SDK DWARF4 line table required")
    index = die.attributes["DW_AT_decl_file"].value
    need(0 < index <= len(line["file_entry"]), "Valid declaration file index required")
    entry = line["file_entry"][index - 1]
    comp_dir = cu.get_top_DIE().attributes["DW_AT_comp_dir"].value.decode()
    directory = Path(comp_dir)
    if entry.dir_index:
        need(entry.dir_index <= len(line["include_directory"]), "Valid source directory index required")
        directory /= line["include_directory"][entry.dir_index - 1].decode()
    return (directory / entry.name.decode()).resolve()


def inspect(elf_path, header, ccdb, mode):
    expected_size, index_bytes = SIZES[mode]
    raw = header.read_bytes()
    need(digest(header) == HEADERS[mode], "Exact selected generated header required")
    rows = json.loads(ccdb.read_bytes())
    shots = [row for row in rows if Path(row["file"]).resolve() == (header.parent / "shots.c").resolve()]
    need(len(shots) == 1, "One actual selected shots consumer required")
    need(not any(re.search(r"(?:^|\s)-D\s*(?:UINTPTR_MAX|UINT32_MAX|__SIZEOF_POINTER__)(?=\W|$)",
                           row.get("command", " ".join(row.get("arguments", [])))) for row in rows),
         "Target width macros must not be overridden")
    guarded = mode != "Original"
    if guarded:
        text = raw.decode()
        for expression in ("sizeof(void *)==4", "sizeof(shot_struct)==" + str(expected_size),
                           "_Alignof(shot_struct)==4",
                           "sizeof(((shot_struct *)0)->curve_index)==" + str(index_bytes)):
            need(expression in text, "Selected target compilation guard missing")

    layouts, consumers, skipped_declarations = [], set(), 0
    with elf_path.open("rb") as stream:
        elf = ELFFile(stream)
        need(elf.elfclass == 32 and elf.header["e_machine"] == "EM_XTENSA" and elf.little_endian,
             "Actual little-endian 32-bit Xtensa ELF required")
        dwarf = elf.get_dwarf_info()
        for cu in dwarf.iter_CUs():
            for die in cu.iter_DIEs():
                name = die.attributes.get("DW_AT_name")
                if die.tag != "DW_TAG_structure_type" or not name or name.value != b"shot_struct":
                    continue
                actual_size = definition_size(die)
                if actual_size is None:
                    skipped_declarations += 1
                    continue
                need(cu["address_size"] == 4, "Actual four-byte target addresses required")
                need(declaration_file(dwarf, cu, die) == header.resolve(),
                     "Emitted shot type must bind the actual selected header")
                need(actual_size == expected_size,
                     "Emitted shot size differs from selected mode")
                members = members_of(die)
                for field in ("previous", "next"):
                    field_type = resolved_type(members[field].get_DIE_from_attribute("DW_AT_type"))
                    need(field_type.tag == "DW_TAG_pointer_type" and type_bytes(field_type) == 4,
                         "Unchanged four-byte pool pointers required")
                index_type = resolved_type(members["curve_index"].get_DIE_from_attribute("DW_AT_type"))
                need(type_bytes(index_type) == index_bytes and
                     index_type.attributes["DW_AT_encoding"].value == ENUM_DW_ATE["DW_ATE_signed"],
                     "Actual signed curve index differs from selected mode")
                for field in ("angle", "velocity"):
                    require_float32(members[field])
                sprite = resolved_type(members["spr"].get_DIE_from_attribute("DW_AT_type"))
                need(sprite.tag == "DW_TAG_structure_type", "Actual nested sprite structure required")
                sprite_members = members_of(sprite)
                for field in ("xcoord", "ycoord", "speed"):
                    require_float32(sprite_members[field])
                if guarded:
                    need(all(members[field].attributes["DW_AT_bit_size"].value == 1
                             for field in ("is_enabled", "is_blinking")),
                         "Actual one-bit Boolean fields required")
                source = cu.get_top_DIE().attributes["DW_AT_name"].value.decode().replace("\\", "/").rsplit("/", 1)[-1]
                need(re.fullmatch(r"[A-Za-z0-9_]+\.c", source), "Safe consumer basename required")
                consumers.add(source)
                layouts.append(expected_size)
    need(layouts and "shots.c" in consumers, "Actual selected shot metadata required")
    return dict(scope="Existing ELF/type metadata only, no target execution",
        mode=mode, elfClass=32, target="Xtensa", endianness="little", pointerBytes=4,
        shotBytes=expected_size, curveIndexBytes=index_bytes, curveIndexSigned=True, floatBytes=4,
        floatFieldsChecked=["angle", "velocity", "spr.xcoord", "spr.ycoord", "spr.speed"],
        booleanBitfields=guarded, matchingTypeDefinitions=len(layouts),
        skippedDeclarationOnlyTypes=skipped_declarations, consumers=sorted(consumers),
        exactHeaderBinding=True, targetCompileGuardsPresent=guarded,
        alignmentCompileGuard=4 if guarded else None, alignmentMeasuredByDwarf=False,
        freshSuccessfulAllConsumerBuildRequiresSeparateEvidence=True,
        rangeEquivalenceRequiresSeparateEvidence=True, gameplayPixelEquivalenceProven=False,
        headerSHA256=digest(header), elfSHA256=digest(elf_path), ccdbSHA256=digest(ccdb))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--elf", type=Path, required=True)
    parser.add_argument("--header", type=Path, required=True)
    parser.add_argument("--ccdb", type=Path, required=True)
    parser.add_argument("--mode", choices=tuple(SIZES), required=True)
    args = parser.parse_args()
    print(json.dumps(inspect(args.elf, args.header, args.ccdb, args.mode)))

"""Build an optional offline Italian model from an authorized Tatoeba TSV.

Python 3.10+, standard library only. Never read an editor, clipboard or user
dictionary. The binary contains sorted one-based dictionary IDs only.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
LIMIT = 32768


def sentences(lines):
    for line in lines:
        fields = line.rstrip().split("\t", 2)
        if len(fields) == 3 and fields[0].isdigit() and fields[1] == "ita":
            yield int(fields[0]), fields[2]


def train(lines, vocab):
    # Re-iterable input. Reserve every tenth ID and exclude exact duplicates
    # even if they occur under other IDs. Unknown words break the chain.
    held = [s for i, s in sentences(lines) if i % 10 == 0]
    reserved = {s.casefold() for s in held}
    ids = {w: i for i, w in enumerate(vocab, 1)}
    base = len(ids) + 1
    counts = Counter()
    for i, s in sentences(lines):
        if i % 10 == 0 or s.casefold() in reserved:
            continue
        a = b = 0
        for word in re.findall(r"[\w'’]+|[^\s]", s.lower()):
            c = ids.get(word, 0)
            if b and c:
                counts[b * base + c] += 1
                if a:
                    counts[(a * base + b) * base + c] += 1
            a, b = b, c

    # Drop rare events. Back off to the preceding word to fill sparse
    # trigram rows. Sorting on ID resolves ties reproducibly.
    choices = defaultdict(list)
    for key, n in counts.items():
        if n >= 3:
            pair, c = divmod(key, base)
            choices[divmod(pair, base)].append((-n, c))
    rows, strength = {}, {}
    for pair in sorted(choices):
        ranked = sorted(choices[pair])
        top = [c for _, c in ranked[:3]]
        if pair[0] and len(top) < 3:
            top += [c for c in rows.get((0, pair[1]), ()) if c not in top]
        if len(top) >= 3:
            rows[pair] = top[:3]
            strength[pair] = -sum(n for n, _ in ranked)
    keep = sorted(rows, key=lambda pair: (-strength[pair], pair))[:LIMIT]
    return {pair: rows[pair] for pair in sorted(keep)}, held


def checksum(values):
    h = 2166136261
    for value in values:
        h = ((h ^ value) * 16777619) & 0xFFFFFFFF
    return h


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corpus", type=Path)
    args = parser.parse_args()
    dictionary = ROOT / "resources/dictionaries/it_IT.txt"
    vocab = sorted({line.split()[0].lower() for line in dictionary.read_text(encoding="utf-8").splitlines()})
    class Corpus:
        def __iter__(self):
            with args.corpus.open(encoding="utf-8") as f:
                yield from f
    rows, held = train(Corpus(), vocab)
    if not rows or len(held) < 4000:
        raise ValueError("Not enough training or evaluation data")
    fingerprint = checksum(ord(c) for word in vocab for c in word + "\0")
    data = [v for pair, result in rows.items() for v in (*pair, *result)]
    out = ROOT / "build/trained/it_IT_context.bin"
    out.parent.mkdir(parents=True, exist_ok=True)
    header = struct.pack("<4sIII", b"OCN1", len(rows), fingerprint, checksum(data))
    out.write_bytes(header + struct.pack(f"<{len(data)}I", *data))
    # Skip three earlier spelling-audit sets.
    (ROOT / "build/it_context_eval.txt").write_text("\n".join(held[3000:4000]) + "\n", encoding="utf-8")
    print(f"{len(rows)} contexts, {out.stat().st_size} bytes, {len(held)} sentences reserved")


if __name__ == "__main__":
    main()

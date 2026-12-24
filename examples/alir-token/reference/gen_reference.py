#!/usr/bin/env python3
"""Pembangkit fixture acuan minbpe BasicTokenizer (Karpathy, MIT).

Pemakaian:
    MINBPE_DIR=/path/ke/minbpe python3 gen_reference.py [fixtures_dir]

Bila MINBPE_DIR diberikan dan berisi paket `minbpe`, skrip memakai
implementasi asli. Bila tidak, skrip memakai salinan fallback algoritma
BasicTokenizer yang identik (diambil dari minbpe MIT, basic.py/base.py).
CI tidak membutuhkan Python/minbpe; fixture sudah disimpan di repositori.
"""
import os
import sys
from pathlib import Path

VOCAB = 300


def load_basic_tokenizer():
    d = os.environ.get("MINBPE_DIR")
    if d:
        sys.path.insert(0, d)
        try:
            from minbpe import BasicTokenizer  # type: ignore
            return BasicTokenizer()
        except Exception:
            pass

    class BasicTokenizer:
        def __init__(self):
            self.merges = {}
            self.vocab = {idx: bytes([idx]) for idx in range(256)}

        def train(self, text, vocab_size):
            data = list(text.encode("utf-8"))
            for i in range(vocab_size - 256):
                stats = {}
                for pair in zip(data, data[1:]):
                    stats[pair] = stats.get(pair, 0) + 1
                pair = max(stats, key=stats.get)
                idx = 256 + i
                out = []
                j = 0
                while j < len(data):
                    if data[j] == pair[0] and j < len(data) - 1 and data[j + 1] == pair[1]:
                        out.append(idx)
                        j += 2
                    else:
                        out.append(data[j])
                        j += 1
                data = out
                self.merges[pair] = idx
                self.vocab[idx] = self.vocab[pair[0]] + self.vocab[pair[1]]

        def encode(self, text):
            data = list(text.encode("utf-8"))
            while len(data) >= 2:
                stats = {}
                for pair in zip(data, data[1:]):
                    stats[pair] = stats.get(pair, 0) + 1
                pair = min(stats, key=lambda p: self.merges.get(p, float("inf")))
                if pair not in self.merges:
                    break
                idx = self.merges[pair]
                out = []
                j = 0
                while j < len(data):
                    if data[j] == pair[0] and j < len(data) - 1 and data[j + 1] == pair[1]:
                        out.append(idx)
                        j += 2
                    else:
                        out.append(data[j])
                        j += 1
                data = out
            return data

        def decode(self, ids):
            return b"".join(self.vocab[i] for i in ids).decode("utf-8", errors="replace")

    return BasicTokenizer()


def model_bytes(tok):
    # Format BasicTokenizer.save() minbpe v1 untuk BasicTokenizer (pola kosong,
    # tanpa special token), lalu baris pasangan merge sesuai urutan train.
    out = "minbpe v1\n\n0\n"
    for a, b in tok.merges:
        out += f"{a} {b}\n"
    return out.encode("utf-8")


def main():
    here = Path(__file__).resolve().parent
    fixtures = Path(sys.argv[1]) if len(sys.argv) > 1 else here.parent / "fixtures"
    corpus = (fixtures / "corpus.txt").read_text(encoding="utf-8")
    holdout = (fixtures / "holdout.txt").read_text(encoding="utf-8")
    tok = load_basic_tokenizer()
    tok.train(corpus, VOCAB)
    assert len(tok.merges) == VOCAB - 256
    ids = tok.encode(corpus)
    assert tok.decode(ids) == corpus
    hids = tok.encode(holdout)
    assert tok.decode(hids) == holdout
    (fixtures / "corpus.model").write_bytes(model_bytes(tok))
    (fixtures / "corpus.ids").write_text(" ".join(map(str, ids)) + "\n", encoding="ascii")
    (fixtures / "holdout.ids").write_text(" ".join(map(str, hids)) + "\n", encoding="ascii")
    print(f"gen_reference: vocab={VOCAB} merges={len(tok.merges)} corpus_ids={len(ids)} holdout_ids={len(hids)}")


if __name__ == "__main__":
    main()

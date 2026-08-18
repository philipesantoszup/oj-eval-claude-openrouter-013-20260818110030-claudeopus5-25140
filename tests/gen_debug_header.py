#!/usr/bin/env python3
"""Write build/map_dbg.hpp: src/map.hpp plus a red-black invariant checker.

The checker is injected here instead of living in the submitted header so the
submitted file stays exactly the required interface.
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ANCHOR = "  private:\n   BaseNode header;"
EXTRA = '''  public:
   // --- debug-only tree validation (not part of the submitted header) ---
   int dbg_black_height(BaseNode *node, bool &ok, const map *self) const {
       if (node == nullptr) return 1;
       if (node->red && ((node->left && node->left->red) || (node->right && node->right->red))) ok = false;
       if (node->left && node->left->parent != node) ok = false;
       if (node->right && node->right->parent != node) ok = false;
       if (node->left && !compare(key_of(node->left), key_of(node))) ok = false;
       if (node->right && !compare(key_of(node), key_of(node->right))) ok = false;
       int lh = dbg_black_height(node->left, ok, self);
       int rh = dbg_black_height(node->right, ok, self);
       if (lh != rh) ok = false;
       return lh + (node->red ? 0 : 1);
   }
   size_t dbg_count(BaseNode *node) const {
       return node == nullptr ? 0 : 1 + dbg_count(node->left) + dbg_count(node->right);
   }
   bool validate() const {
       bool ok = true;
       if (header.parent == nullptr) {
           if (header.left != &header || header.right != &header || node_count != 0) ok = false;
           return ok;
       }
       if (header.parent->parent != &header) ok = false;
       if (header.parent->red) ok = false;
       if (header.left != minimum(header.parent)) ok = false;
       if (header.right != maximum(header.parent)) ok = false;
       dbg_black_height(header.parent, ok, this);
       if (dbg_count(header.parent) != node_count) ok = false;
       return ok;
   }

'''


def main():
    source = open(os.path.join(ROOT, "src", "map.hpp")).read()
    if ANCHOR not in source:
        sys.exit("anchor not found in src/map.hpp")
    patched = source.replace(ANCHOR, EXTRA + ANCHOR, 1)
    patched = patched.replace("SJTU_MAP_HPP", "SJTU_MAP_DBG_HPP")
    out = os.path.join(ROOT, "build", "map_dbg.hpp")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, "w").write(patched)
    print("wrote", out)


if __name__ == "__main__":
    main()

/**
* implement a container like std::map
*/
#ifndef SJTU_MAP_HPP
#define SJTU_MAP_HPP

// only for std::less<T>
#include <functional>
#include <cstddef>
#include "utility.hpp"
#include "exceptions.hpp"

namespace sjtu {

template<
   class Key,
   class T,
   class Compare = std::less <Key>
   > class map {
  public:
   /**
  * the internal type of data.
  * it should have a default constructor, a copy constructor.
  * You can use sjtu::map as value_type by typedef.
    */
   typedef pair<const Key, T> value_type;

  private:
   /**
    * The container is a red-black tree.  The links live in `BaseNode`, which
    * carries no `value_type`; only `TreeNode` does.  That split lets the map
    * own one embedded "header" node even when `Key` or `T` has no default
    * constructor, and it lets erase relink nodes instead of copying payloads,
    * so an iterator only ever dies together with the element it points at.
    *
    *   header.parent -> root         (and root->parent == &header)
    *   header.left   -> leftmost node
    *   header.right  -> rightmost node
    *
    * On an empty tree header.left == header.right == &header.  `end()` is the
    * iterator on the header itself, which is why `--end()` still works on a
    * map that grew after the iterator was taken.
    */
   struct BaseNode {
       BaseNode *parent;
       BaseNode *left;
       BaseNode *right;
       bool red;
   };

   struct TreeNode : public BaseNode {
       value_type data;
       explicit TreeNode(const value_type &value) : data(value) {}
   };

   static value_type &data_of(BaseNode *node) {
       return static_cast<TreeNode *>(node)->data;
   }

   static const Key &key_of(BaseNode *node) {
       return static_cast<TreeNode *>(node)->data.first;
   }

   static BaseNode *minimum(BaseNode *node) {
       while (node->left) node = node->left;
       return node;
   }

   static BaseNode *maximum(BaseNode *node) {
       while (node->right) node = node->right;
       return node;
   }

   /// The node following `node` in key order; the header when `node` is last.
   static BaseNode *successor(BaseNode *node) {
       if (node->right) return minimum(node->right);
       BaseNode *up = node->parent;
       while (node == up->right) {
           node = up;
           up = up->parent;
       }
       // The test guards a one-node tree, where the loop already stepped onto
       // the header (whose right link is the root).
       return node->right == up ? node : up;
   }

   /// The node preceding `node`; only called when a predecessor exists.
   static BaseNode *predecessor(BaseNode *node) {
       if (node->left) return maximum(node->left);
       BaseNode *up = node->parent;
       while (node == up->left) {
           node = up;
           up = up->parent;
       }
       return up;
   }

  public:
   /**
  * see BidirectionalIterator at CppReference for help.
  *
  * if there is anything wrong throw invalid_iterator.
  *     like it = map.begin(); --it;
  *       or it = map.end(); ++end();
    */
   class const_iterator;

   /**
    * Everything `iterator` and `const_iterator` have in common: the position,
    * the stepping (which also does the range checking) and the comparisons.
    * Keeping the comparisons here is what lets an `iterator` be compared with
    * a `const_iterator` in either order.
    */
   class iterator_base {
       friend class map;

      protected:
       BaseNode *cur;
       const map *owner;

       iterator_base() : cur(nullptr), owner(nullptr) {}

       iterator_base(BaseNode *cur, const map *owner) : cur(cur), owner(owner) {}

       void step_forward() {
           if (owner == nullptr || cur == nullptr || cur == &owner->header) {
               throw invalid_iterator();
           }
           cur = successor(cur);
       }

       void step_backward() {
           if (owner == nullptr || cur == nullptr) throw invalid_iterator();
           if (cur == &owner->header) {
               // --end() is the last element, as long as there is one.
               if (owner->node_count == 0) throw invalid_iterator();
               cur = owner->header.right;
           } else {
               if (cur == owner->header.left) throw invalid_iterator();
               cur = predecessor(cur);
           }
       }

      public:
       /**
    * a operator to check whether two iterators are same (pointing to the same memory).
        */
       bool operator==(const iterator_base &rhs) const {
           return cur == rhs.cur && owner == rhs.owner;
       }

       /**
    * some other operator for iterator.
        */
       bool operator!=(const iterator_base &rhs) const {
           return !(*this == rhs);
       }
   };

   class iterator : public iterator_base {
       friend class map;

      private:
       iterator(BaseNode *cur, const map *owner) : iterator_base(cur, owner) {}

      public:
       iterator() : iterator_base() {}

       iterator(const iterator &other) : iterator_base(other) {}

       /**
    * TODO iter++
        */
       iterator operator++(int) {
           iterator backup(*this);
           this->step_forward();
           return backup;
       }

       /**
    * TODO ++iter
        */
       iterator &operator++() {
           this->step_forward();
           return *this;
       }

       /**
    * TODO iter--
        */
       iterator operator--(int) {
           iterator backup(*this);
           this->step_backward();
           return backup;
       }

       /**
    * TODO --iter
        */
       iterator &operator--() {
           this->step_backward();
           return *this;
       }

       value_type &operator*() const {
           return data_of(this->cur);
       }

       /**
    * for the support of it->first.
    * See <http://kelvinh.github.io/blog/2013/11/20/overloading-of-member-access-operator-dash-greater-than-symbol-in-cpp/> for help.
        */
       value_type *operator->() const
           noexcept {
           return &data_of(this->cur);
       }
   };

   class const_iterator : public iterator_base {
       friend class map;

      private:
       const_iterator(BaseNode *cur, const map *owner) : iterator_base(cur, owner) {}

      public:
       const_iterator() : iterator_base() {}

       const_iterator(const const_iterator &other) : iterator_base(other) {}

       const_iterator(const iterator &other) : iterator_base(other) {}

       const_iterator operator++(int) {
           const_iterator backup(*this);
           this->step_forward();
           return backup;
       }

       const_iterator &operator++() {
           this->step_forward();
           return *this;
       }

       const_iterator operator--(int) {
           const_iterator backup(*this);
           this->step_backward();
           return backup;
       }

       const_iterator &operator--() {
           this->step_backward();
           return *this;
       }

       const value_type &operator*() const {
           return data_of(this->cur);
       }

       const value_type *operator->() const
           noexcept {
           return &data_of(this->cur);
       }
   };

   /**
  * TODO two constructors
    */
   map() : node_count(0) {
       reset_header();
   }

   map(const map &other) : node_count(other.node_count), compare(other.compare) {
       reset_header();
       if (other.node_count == 0) return;
       header.parent = clone(other.header.parent, &header);
       header.left = minimum(header.parent);
       header.right = maximum(header.parent);
   }

   /**
  * TODO assignment operator
    */
   map &operator=(const map &other) {
       if (this == &other) return *this;
       clear();
       compare = other.compare;
       if (other.node_count != 0) {
           header.parent = clone(other.header.parent, &header);
           header.left = minimum(header.parent);
           header.right = maximum(header.parent);
           node_count = other.node_count;
       }
       return *this;
   }

   /**
  * TODO Destructors
    */
   ~map() {
       destroy(header.parent);
   }

   /**
  * TODO
  * access specified element with bounds checking
  * Returns a reference to the mapped value of the element with key equivalent to key.
  * If no such element exists, an exception of type `index_out_of_bound'
    */
   T &at(const Key &key) {
       BaseNode *node = locate(key);
       if (node == nullptr) throw index_out_of_bound();
       return data_of(node).second;
   }

   const T &at(const Key &key) const {
       BaseNode *node = locate(key);
       if (node == nullptr) throw index_out_of_bound();
       return data_of(node).second;
   }

   /**
  * TODO
  * access specified element
  * Returns a reference to the value that is mapped to a key equivalent to key,
  *   performing an insertion if such key does not already exist.
    */
   T &operator[](const Key &key) {
       BaseNode *parent = &header;
       BaseNode *node = header.parent;
       bool to_left = true;
       while (node) {
           parent = node;
           if (compare(key, key_of(node))) {
               to_left = true;
               node = node->left;
           } else if (compare(key_of(node), key)) {
               to_left = false;
               node = node->right;
           } else {
               return data_of(node).second;
           }
       }
       TreeNode *fresh = new TreeNode(value_type(key, T()));
       attach(fresh, parent, to_left);
       return fresh->data.second;
   }

   /**
  * behave like at() throw index_out_of_bound if such key does not exist.
    */
   const T &operator[](const Key &key) const {
       return at(key);
   }

   /**
  * return a iterator to the beginning
    */
   iterator begin() {
       return iterator(header.left, this);
   }

   const_iterator cbegin() const {
       return const_iterator(header.left, this);
   }

   /**
  * return a iterator to the end
  * in fact, it returns past-the-end.
    */
   iterator end() {
       return iterator(&header, this);
   }

   const_iterator cend() const {
       return const_iterator(const_cast<BaseNode *>(&header), this);
   }

   /**
  * checks whether the container is empty
  * return true if empty, otherwise false.
    */
   bool empty() const {
       return node_count == 0;
   }

   /**
  * returns the number of elements.
    */
   size_t size() const {
       return node_count;
   }

   /**
  * clears the contents
    */
   void clear() {
       destroy(header.parent);
       reset_header();
       node_count = 0;
   }

   /**
  * insert an element.
  * return a pair, the first of the pair is
  *   the iterator to the new element (or the element that prevented the insertion),
  *   the second one is true if insert successfully, or false.
    */
   pair<iterator, bool> insert(const value_type &value) {
       BaseNode *parent = &header;
       BaseNode *node = header.parent;
       bool to_left = true;
       while (node) {
           parent = node;
           if (compare(value.first, key_of(node))) {
               to_left = true;
               node = node->left;
           } else if (compare(key_of(node), value.first)) {
               to_left = false;
               node = node->right;
           } else {
               return pair<iterator, bool>(iterator(node, this), false);
           }
       }
       TreeNode *fresh = new TreeNode(value);
       attach(fresh, parent, to_left);
       return pair<iterator, bool>(iterator(fresh, this), true);
   }

   /**
  * erase the element at pos.
  *
  * throw if pos pointed to a bad element (pos == this->end() || pos points an element out of this)
    */
   void erase(iterator pos) {
       if (pos.owner != this || pos.cur == nullptr || pos.cur == &header) {
           throw invalid_iterator();
       }
       delete static_cast<TreeNode *>(unlink(pos.cur));
       --node_count;
   }

   /**
  * Returns the number of elements with key
  *   that compares equivalent to the specified argument,
  *   which is either 1 or 0
  *     since this container does not allow duplicates.
  * The default method of check the equivalence is !(a < b || b > a)
    */
   size_t count(const Key &key) const {
       return locate(key) == nullptr ? 0 : 1;
   }

   /**
  * Finds an element with key equivalent to key.
  * key value of the element to search for.
  * Iterator to an element with key equivalent to key.
  *   If no such element is found, past-the-end (see end()) iterator is returned.
    */
   iterator find(const Key &key) {
       BaseNode *node = locate(key);
       return node == nullptr ? end() : iterator(node, this);
   }

   const_iterator find(const Key &key) const {
       BaseNode *node = locate(key);
       return node == nullptr ? cend() : const_iterator(node, this);
   }

  private:
   BaseNode header;
   size_t node_count;
   Compare compare;

   void reset_header() {
       header.parent = nullptr;
       header.left = &header;
       header.right = &header;
       header.red = true;
   }

   /// The node holding `key`, or nullptr when the key is absent.
   BaseNode *locate(const Key &key) const {
       BaseNode *node = header.parent;
       while (node) {
           if (compare(key, key_of(node))) node = node->left;
           else if (compare(key_of(node), key)) node = node->right;
           else break;
       }
       return node;
   }

   /// Deep copy of a subtree, keeping both shape and colours.
   static BaseNode *clone(BaseNode *source, BaseNode *parent) {
       TreeNode *node = new TreeNode(data_of(source));
       node->parent = parent;
       node->left = nullptr;
       node->right = nullptr;
       node->red = source->red;
       try {
           if (source->left) node->left = clone(source->left, node);
           if (source->right) node->right = clone(source->right, node);
       } catch (...) {
           destroy(node);
           throw;
       }
       return node;
   }

   static void destroy(BaseNode *node) {
       if (node == nullptr) return;
       destroy(node->left);
       destroy(node->right);
       delete static_cast<TreeNode *>(node);
   }

   // --------------------------------------------------------------- rotations
   void rotate_left(BaseNode *node) {
       BaseNode *pivot = node->right;
       node->right = pivot->left;
       if (pivot->left) pivot->left->parent = node;
       pivot->parent = node->parent;
       if (node == header.parent) header.parent = pivot;
       else if (node == node->parent->left) node->parent->left = pivot;
       else node->parent->right = pivot;
       pivot->left = node;
       node->parent = pivot;
   }

   void rotate_right(BaseNode *node) {
       BaseNode *pivot = node->left;
       node->left = pivot->right;
       if (pivot->right) pivot->right->parent = node;
       pivot->parent = node->parent;
       if (node == header.parent) header.parent = pivot;
       else if (node == node->parent->right) node->parent->right = pivot;
       else node->parent->left = pivot;
       pivot->right = node;
       node->parent = pivot;
   }

   // ------------------------------------------------------------------ insert
   /// Hangs `fresh` under `parent` on the requested side, then rebalances.
   void attach(BaseNode *fresh, BaseNode *parent, bool to_left) {
       fresh->parent = parent;
       fresh->left = nullptr;
       fresh->right = nullptr;
       fresh->red = true;
       if (to_left) {
           parent->left = fresh;             // this is also header.left when the tree was empty
           if (parent == &header) {
               header.parent = fresh;
               header.right = fresh;
           } else if (parent == header.left) {
               header.left = fresh;
           }
       } else {
           parent->right = fresh;
           if (parent == header.right) header.right = fresh;
       }

       // Restore "a red node has no red child".
       BaseNode *node = fresh;
       while (node != header.parent && node->parent->red) {
           BaseNode *grand = node->parent->parent;
           if (node->parent == grand->left) {
               BaseNode *uncle = grand->right;
               if (uncle && uncle->red) {
                   node->parent->red = false;
                   uncle->red = false;
                   grand->red = true;
                   node = grand;
               } else {
                   if (node == node->parent->right) {
                       node = node->parent;
                       rotate_left(node);
                   }
                   node->parent->red = false;
                   grand->red = true;
                   rotate_right(grand);
               }
           } else {
               BaseNode *uncle = grand->left;
               if (uncle && uncle->red) {
                   node->parent->red = false;
                   uncle->red = false;
                   grand->red = true;
                   node = grand;
               } else {
                   if (node == node->parent->left) {
                       node = node->parent;
                       rotate_right(node);
                   }
                   node->parent->red = false;
                   grand->red = true;
                   rotate_left(grand);
               }
           }
       }
       header.parent->red = false;
       ++node_count;
   }

   // ------------------------------------------------------------------- erase
   /**
    * Takes `target` out of the tree and rebalances.  The returned node is the
    * one the caller must delete, and it is always `target` itself: a two-child
    * erase moves the successor by relinking pointers instead of copying the
    * payload, which is what keeps iterators to other elements valid.
    */
   BaseNode *unlink(BaseNode *target) {
       BaseNode *removed = target;   // the node that leaves its place in the tree
       BaseNode *child = nullptr;    // its only child, if it has one
       BaseNode *child_parent = nullptr;

       if (removed->left == nullptr) {
           child = removed->right;
       } else if (removed->right == nullptr) {
           child = removed->left;
       } else {
           removed = minimum(removed->right);
           child = removed->right;
       }

       if (removed != target) {
           // Move the successor into target's place.
           target->left->parent = removed;
           removed->left = target->left;
           if (removed != target->right) {
               child_parent = removed->parent;
               if (child) child->parent = removed->parent;
               removed->parent->left = child;
               removed->right = target->right;
               target->right->parent = removed;
           } else {
               child_parent = removed;
           }
           if (header.parent == target) header.parent = removed;
           else if (target->parent->left == target) target->parent->left = removed;
           else target->parent->right = removed;
           removed->parent = target->parent;
           bool colour = removed->red;
           removed->red = target->red;
           target->red = colour;
           removed = target;         // target now carries the colour that left the tree
       } else {
           child_parent = removed->parent;
           if (child) child->parent = removed->parent;
           if (header.parent == target) header.parent = child;
           else if (target->parent->left == target) target->parent->left = child;
           else target->parent->right = child;
           if (header.left == target) {
               header.left = target->right ? minimum(child) : target->parent;
           }
           if (header.right == target) {
               header.right = target->left ? maximum(child) : target->parent;
           }
       }

       if (removed->red) return removed;   // dropping a red node breaks nothing

       // A black node vanished, so `child`'s paths are one black short.
       while (child != header.parent && (child == nullptr || !child->red)) {
           if (child == child_parent->left) {
               BaseNode *sibling = child_parent->right;
               if (sibling->red) {
                   sibling->red = false;
                   child_parent->red = true;
                   rotate_left(child_parent);
                   sibling = child_parent->right;
               }
               if ((sibling->left == nullptr || !sibling->left->red) &&
                   (sibling->right == nullptr || !sibling->right->red)) {
                   sibling->red = true;
                   child = child_parent;
                   child_parent = child_parent->parent;
               } else {
                   if (sibling->right == nullptr || !sibling->right->red) {
                       sibling->left->red = false;
                       sibling->red = true;
                       rotate_right(sibling);
                       sibling = child_parent->right;
                   }
                   sibling->red = child_parent->red;
                   child_parent->red = false;
                   if (sibling->right) sibling->right->red = false;
                   rotate_left(child_parent);
                   return removed;
               }
           } else {
               BaseNode *sibling = child_parent->left;
               if (sibling->red) {
                   sibling->red = false;
                   child_parent->red = true;
                   rotate_right(child_parent);
                   sibling = child_parent->left;
               }
               if ((sibling->left == nullptr || !sibling->left->red) &&
                   (sibling->right == nullptr || !sibling->right->red)) {
                   sibling->red = true;
                   child = child_parent;
                   child_parent = child_parent->parent;
               } else {
                   if (sibling->left == nullptr || !sibling->left->red) {
                       sibling->right->red = false;
                       sibling->red = true;
                       rotate_left(sibling);
                       sibling = child_parent->left;
                   }
                   sibling->red = child_parent->red;
                   child_parent->red = false;
                   if (sibling->left) sibling->left->red = false;
                   rotate_right(child_parent);
                   return removed;
               }
           }
       }
       if (child) child->red = false;
       return removed;
   }
};

}

#endif

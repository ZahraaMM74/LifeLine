#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

// أوقات الانتظار المستهدفة بالثواني لكل مستوى ESI (1..5) - بالثواني حتى يظهر الـ Aging أثناء العرض
constexpr double TARGET_WAIT[6] = {0, 0, 15, 30, 45, 60};

struct Patient {
    std::string pid;
    std::string name;
    int esi;               // 1 = الأخطر ... 5 = الأقل خطورة
    double arrival;        // وقت الدخول بالثواني
    std::string complaint;
};

// المفتاح المركب (tier, deadline, seq) - Section 7 بالتقرير
struct Key {
    int tier;
    double deadline;
    long seq;
    bool operator<(const Key& o) const {
        return std::tie(tier, deadline, seq) < std::tie(o.tier, o.deadline, o.seq);
    }
};

// عنصر من مصفوفة الـ Heap (للعرض في الواجهة)
struct HeapItem {
    Patient patient;
    Key key;
};

class TriageHeap {
private:
    struct Entry {
        Key key;
        Patient patient;
    };

    std::vector<Entry> a_;
    std::unordered_map<std::string, std::size_t> pos_;  // pid -> index
    long seq_ = 0;
    long swaps_ = 0;  // عدّاد التبديلات الكلي (يعرضه الداشبورد)

    static Key makeKey(const Patient& p, long seq) {
        int tier = (p.esi == 1) ? 0 : 1;
        return Key{tier, p.arrival + TARGET_WAIT[p.esi], seq};
    }

    void swapAt(std::size_t i, std::size_t j) {
        std::swap(a_[i], a_[j]);
        pos_[a_[i].patient.pid] = i;
        pos_[a_[j].patient.pid] = j;
        ++swaps_;
    }

    std::size_t siftUp(std::size_t i) {
        while (i > 0) {
            std::size_t parent = (i - 1) / 2;
            if (!(a_[i].key < a_[parent].key)) break;
            swapAt(i, parent);
            i = parent;
        }
        return i;
    }

    std::size_t siftDown(std::size_t i) {
        const std::size_t n = a_.size();
        for (;;) {
            std::size_t left = 2 * i + 1, right = 2 * i + 2, small = i;
            if (left < n && a_[left].key < a_[small].key) small = left;
            if (right < n && a_[right].key < a_[small].key) small = right;
            if (small == i) break;
            swapAt(i, small);
            i = small;
        }
        return i;
    }

    Patient removeAt(std::size_t i) {
        std::size_t last = a_.size() - 1;
        if (i != last) swapAt(i, last);
        Patient removed = a_.back().patient;
        a_.pop_back();
        pos_.erase(removed.pid);
        if (i < a_.size()) {
            if (siftUp(i) == i) siftDown(i);
        }
        return removed;
    }

public:
    std::size_t size() const { return a_.size(); }
    bool empty() const { return a_.empty(); }
    long swaps() const { return swaps_; }

    // O(log n)
    void push(const Patient& p) {
        if (pos_.count(p.pid)) throw std::invalid_argument("Duplicate patient ID");
        a_.push_back({makeKey(p, seq_++), p});
        pos_[p.pid] = a_.size() - 1;
        siftUp(a_.size() - 1);
    }

    // O(1)
    const Patient* peek() const { return a_.empty() ? nullptr : &a_[0].patient; }

    // O(log n)
    Patient pop() {
        if (a_.empty()) throw std::out_of_range("Triage queue is empty");
        return removeAt(0);
    }

    // O(log n) عبر الـ Hash Map
    Patient remove(const std::string& pid) {
        if (!pos_.count(pid)) throw std::invalid_argument("Patient ID not found");
        return removeAt(pos_.at(pid));
    }

    // تغيير مستوى الخطورة (تدهور أو تحسّن) - O(log n)، نحتفظ بالـ seq القديم
    void reclassify(const std::string& pid, int newEsi) {
        if (!pos_.count(pid)) return;
        std::size_t i = pos_.at(pid);
        a_[i].patient.esi = newEsi;
        a_[i].key = makeKey(a_[i].patient, a_[i].key.seq);
        if (siftUp(i) == i) siftDown(i);
    }

    // Floyd: إدخال دفعة كبيرة (Mass-casualty) بزمن O(n) - Section 6.5
    void bulkLoad(const std::vector<Patient>& ps) {
        for (const Patient& p : ps) {
            if (pos_.count(p.pid)) throw std::invalid_argument("Duplicate patient ID");
            a_.push_back({makeKey(p, seq_++), p});
            pos_[p.pid] = a_.size() - 1;
        }
        for (std::size_t i = a_.size() / 2; i-- > 0;) siftDown(i);
    }

    // مصفوفة الـ Heap كما هي (للرسم الشجري في الواجهة)
    std::vector<HeapItem> heapArray() const {
        std::vector<HeapItem> out;
        out.reserve(a_.size());
        for (const Entry& e : a_) out.push_back({e.patient, e.key});
        return out;
    }

    std::vector<Patient> getOrderedPatients() const {
        TriageHeap copy = *this;
        std::vector<Patient> ordered;
        while (!copy.empty()) ordered.push_back(copy.pop());
        return ordered;
    }
};

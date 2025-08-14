/*
 * Copyright 2022 JetBrains s.r.o. Use of this source code is governed by the Apache 2.0 license
 * that can be found in the LICENSE file.
 */

#include "Heap.hpp"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cinttypes>
#include <new>
#include <vector>

#include "AtomicStack.hpp"
#include "CustomLogging.hpp"
#include "ExtraObjectData.hpp"
#include "GCApi.hpp"
#include "Memory.h"
#include "ThreadRegistry.hpp"
#if KONAN_OHOS
#include <hilog/log.h>
#endif
namespace kotlin::alloc {

void Heap::PrepareForGC() noexcept {
    CustomAllocDebug("Heap::PrepareForGC()");
    nextFitPages_.PrepareForGC();
    singleObjectPages_.PrepareForGC();
    for (int blockSize = 0; blockSize <= FixedBlockPage::MAX_BLOCK_SIZE; ++blockSize) {
        fixedBlockPages_[blockSize].PrepareForGC();
    }
    fixedBlockExtraObjectPages_.PrepareForGC();
    singleExtraObjectPages_.PrepareForGC();
}

FinalizerQueue Heap::Sweep(gc::GCHandle gcHandle) noexcept {
    FinalizerQueue finalizerQueue;
    CustomAllocDebug("Heap: before sweep FinalizerQueue size == %zu", finalizerQueue.size());
    CustomAllocDebug("Heap::Sweep()");
    {
        auto sweepHandle = gcHandle.sweep();
        for (int blockSize = 0; blockSize <= FixedBlockPage::MAX_BLOCK_SIZE; ++blockSize) {
            fixedBlockPages_[blockSize].Sweep(sweepHandle, finalizerQueue);
        }
        nextFitPages_.Sweep(sweepHandle, finalizerQueue);
        singleObjectPages_.Sweep(sweepHandle, finalizerQueue);
    }
    CustomAllocDebug("Heap: before extra sweep FinalizerQueue size == %zu", finalizerQueue.size());
    {
        auto sweepHandle = gcHandle.sweepExtraObjects();
        fixedBlockExtraObjectPages_.Sweep(sweepHandle, finalizerQueue);
        singleExtraObjectPages_.Sweep(sweepHandle, finalizerQueue);
    }
    // wait for concurrent assistants to finish sweeping the last popped page
    while (concurrentSweepersCount_.load(std::memory_order_acquire) > 0) {
        std::this_thread::yield();
    }
    CustomAllocDebug("Heap::Sweep done");
    return finalizerQueue;
}

NextFitPage* Heap::GetNextFitPage(uint32_t cellCount, FinalizerQueue& finalizerQueue) noexcept {
    CustomAllocDebug("Heap::GetNextFitPage()");
    return nextFitPages_.GetPage(cellCount, finalizerQueue, concurrentSweepersCount_);
}

FixedBlockPage* Heap::GetFixedBlockPage(uint32_t cellCount, FinalizerQueue& finalizerQueue) noexcept {
    CustomAllocDebug("Heap::GetFixedBlockPage()");
    return fixedBlockPages_[cellCount].GetPage(cellCount, finalizerQueue, concurrentSweepersCount_);
}

SingleObjectPage* Heap::GetSingleObjectPage(uint64_t cellCount) noexcept {
    CustomAllocInfo("CustomAllocator::GetSingleObjectPage(%" PRIu64 ")", cellCount);
    return singleObjectPages_.NewPage(cellCount);
}

FixedBlockPage* Heap::GetFixedBlockExtraObjectPage(FinalizerQueue& finalizerQueue) noexcept {
    CustomAllocInfo("CustomAllocator::GetFixedBlockExtraObjectPage()");
    auto cellCount = ExtraObjectCell::size().inCells();
    return fixedBlockExtraObjectPages_.GetPage(cellCount, finalizerQueue, concurrentSweepersCount_);
}

SingleObjectPage* Heap::GetSingleExtraObjectPage() noexcept {
    CustomAllocInfo("CustomAllocator::GetSingleExtraObjectPage()");
    return singleExtraObjectPages_.NewPage(ExtraObjectCell::size().inCells());
}

void Heap::AddToFinalizerQueue(FinalizerQueue queue) noexcept {
    std::unique_lock guard(pendingFinalizerQueueMutex_);
    pendingFinalizerQueue_.mergeFrom(std::move(queue));
}

FinalizerQueue Heap::ExtractFinalizerQueue() noexcept {
    std::unique_lock guard(pendingFinalizerQueueMutex_);
    return std::move(pendingFinalizerQueue_);
}

std::vector<ObjHeader*> Heap::GetAllocatedObjects() noexcept {
    std::vector<ObjHeader*> allocated;
    for (int blockSize = 0; blockSize <= FixedBlockPage::MAX_BLOCK_SIZE; ++blockSize) {
        for (auto* page : fixedBlockPages_[blockSize].GetPages()) {
            for (auto* block : page->GetAllocatedBlocks()) {
                allocated.push_back(reinterpret_cast<CustomHeapObject*>(block)->object());
            }
        }
    }
    for (auto* page : nextFitPages_.GetPages()) {
        for (auto* block : page->GetAllocatedBlocks()) {
            allocated.push_back(reinterpret_cast<CustomHeapObject*>(block)->object());
        }
    }
    for (auto* page : singleObjectPages_.GetPages()) {
        for (auto* block : page->GetAllocatedBlocks()) {
            allocated.push_back(reinterpret_cast<CustomHeapObject*>(block)->object());
        }
    }
    std::vector<ObjHeader*> unfinalized;
    for (auto* block: allocated) {
        if (!block->has_meta_object() || !mm::ExtraObjectData::Get(block)->getFlag(mm::ExtraObjectData::FLAGS_FINALIZED)) {
            unfinalized.push_back(block);
        }
    }
    return unfinalized;
}

void Heap::ClearForTests() noexcept {
    for (int blockSize = 0; blockSize <= FixedBlockPage::MAX_BLOCK_SIZE; ++blockSize) {
        fixedBlockPages_[blockSize].Clear();
    }
    nextFitPages_.Clear();
    singleObjectPages_.Clear();
    fixedBlockExtraObjectPages_.Clear();
    singleExtraObjectPages_.Clear();
}

// region KONAN_OHOS
void Heap::onFinishGC() noexcept {
    TraverseFixedBlockPages();
    TraverseNextFitPages();
    TraverseSingleObjectPages();
}

void Heap::TraverseFixedBlockPages() noexcept {
    // FixedBlockPage 特殊处理
    size_t ready = 0, empty = 0, used = 0, unswept = 0;
    for (int bs = 0; bs <= FixedBlockPage::MAX_BLOCK_SIZE; ++bs) {
        auto& store = fixedBlockPages_[bs];
        ready += store.ready_.size();
        empty += store.empty_.size();
        used += store.used_.size();
        unswept += store.unswept_.size();
    }

    fixedPageCount_.fetch_add(ready + empty + used + unswept);

    OH_LOG_Print(LOG_APP, LOG_INFO, 0, "Heap", "[KN][gc]: FixPageStore: this=%{public}p, ready=%{public}zu empty=%{public}zu used=%{public}zu unswept=%{public}zu", this, ready, empty, used, unswept);
}

void Heap::TraverseNextFitPages() noexcept {
    size_t ready = nextFitPages_.ready_.size();
    size_t empty = nextFitPages_.empty_.size();
    size_t used = nextFitPages_.used_.size();
    size_t unswept = nextFitPages_.unswept_.size();

    OH_LOG_Print(LOG_APP, LOG_INFO, 0, "Heap", "[KN][gc]: NextFitPageStore: ready=%{public}zu empty=%{public}zu used=%{public}zu unswept=%{public}zu", ready, empty, used, unswept);
}

void Heap::TraverseSingleObjectPages() noexcept {
    size_t used = singleObjectPages_.used_.size();
    size_t unswept = singleObjectPages_.unswept_.size();

    OH_LOG_Print(LOG_APP, LOG_INFO, 0, "Heap", "[KN][gc]: SingleObjectPageStore: used=%{public}zu unswept=%{public}zu", used, unswept);
}
// endregion

} // namespace kotlin::alloc

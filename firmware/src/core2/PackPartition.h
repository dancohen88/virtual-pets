#pragma once
// The pet's asset pack in its own flash partition ("pack" in partitions.csv, subtype 0x40),
// written by the upload beside the firmware (scripts/pack_partition.py).
//
// Pictures are read with esp_partition_read when first decoded (the ImageCache keeps them).
// Sounds play from the pack while the game runs on, so their span is memory-mapped once: the
// cache MMU maps flash into the CPU's data address space in 64 KB pages, 4 MB at most, shared
// with the firmware's constants. The whole pack is too big for that window; its sounds fit.
#include <esp_partition.h>

#include <cstddef>
#include <cstdint>

#include "petcore/Sprites.h"

class PartitionPackSource : public petcore::PackSource {
 public:
  // Find the partition; `length` is how much of it the upload wrote. False if it's missing.
  bool begin(size_t length) {
    part_ = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, static_cast<esp_partition_subtype_t>(0x40), "pack");
    if (part_ == nullptr || length == 0 || length > part_->size) {
      part_ = nullptr;
      return false;
    }
    length_ = length;
    return true;
  }
  size_t size() const override { return length_; }
  bool read(size_t offset, void* dst, size_t n) const override {
    if (part_ == nullptr || offset > length_ || n > length_ - offset) return false;
    return esp_partition_read(part_, offset, dst, n) == ESP_OK;
  }
  const uint8_t* map(size_t offset, size_t n) override {
    if (part_ == nullptr || offset > length_ || n > length_ - offset) return nullptr;
    const void* p = nullptr;
    esp_partition_mmap_handle_t handle;  // kept mapped for the life of the program
    if (esp_partition_mmap(part_, offset, n, ESP_PARTITION_MMAP_DATA, &p, &handle) != ESP_OK) return nullptr;
    return static_cast<const uint8_t*>(p);
  }

 private:
  const esp_partition_t* part_ = nullptr;
  size_t length_ = 0;
};

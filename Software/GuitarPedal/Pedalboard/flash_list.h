#pragma once
#include "daisy_seed.h"
#include <stdint.h>
#include <string.h>

namespace bkshepherd {

/** A list of small records in the Seed's flash chip, one 4 KB sector each. Deleting one leaves a
    gap in flash that the list skips, so a record never moves: its sector number works as a lasting
    id, while its index is just its place in the list today. Every record starts with the magic
    number and the format it was saved with. T must start with uint32_t magic, format. The first kInBase records sit from kBase on, any more from
    kMoreBase on, so a list can grow without moving what is saved. Main loop only. */
template <typename T, uint32_t kBase, int kMax, uint32_t kMagic, uint32_t kFormat, int kInBase = kMax, uint32_t kMoreBase = 0>
class FlashList {
  public:
    static constexpr uint32_t kSector = 4096;
    static_assert(sizeof(T) <= kSector, "a record must fit in one sector");
    static_assert(kMax <= 256, "ids are kept in one byte");

    void Init(daisy::QSPIHandle *flash) {
        m_flash = flash;
        Scan();
    }

    int Count() const { return m_count; }
    const T *Get(int index) const { return index >= 0 && index < m_count ? InSector(m_sectorOf[index]) : nullptr; }

    /** Lasting id of record `index` (0..kMax-1), or -1. */
    int IdOf(int index) const { return index >= 0 && index < m_count ? m_sectorOf[index] : -1; }
    /** Where the record with this id is in the list, or -1 if it is gone. */
    int IndexOf(int id) const {
        for (int i = 0; i < m_count; i++) {
            if (m_sectorOf[i] == id) {
                return i;
            }
        }
        return -1;
    }

    /** Store a new record, last in the list (or in a gap once the end is reached). Index, or -1 if full. */
    int Add(T &record) {
        if (m_flash == nullptr || m_count >= kMax) {
            return -1;
        }
        int sector = m_count > 0 ? m_sectorOf[m_count - 1] + 1 : 0;
        if (sector >= kMax) {
            for (sector = 0; InSector(sector) != nullptr; sector++) {
            }
        }
        Write(sector, record);
        return IndexOf(sector);
    }

    /** Store over record `index`. `record` must not point into the flash itself. */
    bool Replace(int index, T &record) {
        if (Get(index) == nullptr) {
            return false;
        }
        Write(m_sectorOf[index], record);
        return true;
    }

    bool Delete(int index) {
        if (Get(index) == nullptr) {
            return false;
        }
        const uint32_t address = Address(m_sectorOf[index]);
        m_flash->Erase(address, address + kSector);
        SCB_InvalidateDCache_by_Addr((uint32_t *)m_flash->GetData(address), kSector);
        Scan();
        return true;
    }

  private:
    static uint32_t Address(int sector) {
        return sector < kInBase ? kBase + (uint32_t)sector * kSector : kMoreBase + (uint32_t)(sector - kInBase) * kSector;
    }

    const T *InSector(int sector) const {
        const T *p = (const T *)m_flash->GetData(Address(sector));
        return p->magic == kMagic && p->format >= 1 && p->format <= kFormat ? p : nullptr;
    }

    void Scan() {
        m_count = 0;
        for (int sector = 0; m_flash != nullptr && sector < kMax; sector++) {
            if (InSector(sector) != nullptr) {
                m_sectorOf[m_count++] = (uint8_t)sector;
            }
        }
    }

    void Write(int sector, T &record) {
        record.magic = kMagic;
        record.format = kFormat;
        const uint32_t address = Address(sector);
        m_flash->Erase(address, address + kSector);
        m_flash->Write(address, sizeof(record), (uint8_t *)&record);
        SCB_InvalidateDCache_by_Addr((uint32_t *)m_flash->GetData(address), kSector);
        Scan();
    }

    daisy::QSPIHandle *m_flash = nullptr;
    uint8_t m_sectorOf[kMax];
    int m_count = 0;
};

} // namespace bkshepherd

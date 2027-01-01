<template>
  <div class="page fas-data-page h-full flex flex-col overflow-hidden bg-surface">
    <div class="max-w-3xl mx-auto h-full flex flex-col w-full">
      <div class="flex-none p-5 pb-3">
        <div class="flex items-center gap-4 mb-2">
          <button @click="router.back()" class="text-on-surface transition-colors">
            <ArrowLeftIcon class="w-6 h-6 cursor-pointer rtl:rotate-180" />
          </button>
        </div>
      </div>

      <div class="scrollbar-hidden pb-safe-nav flex-1 min-h-0 overflow-y-scroll px-5">
        <div class="space-y-6">
          <h1 class="text-4xl text-on-surface mt-12 mb-6">
            {{ $t('fas_data.title') }}
          </h1>

          <div class="bg-primary-container rounded-3xl p-5 -mx-1.5">
            <div class="flex items-center justify-between">
              <div class="flex items-center gap-3">
                <h2 class="text-base font-medium text-on-primary-container">
                  {{ $t('fas_data.toggle_title') }}
                </h2>
              </div>
              <ToggleSwitch
                :model-value="encoreConfigStore.isFasDataCollectionEnabled"
                :disabled="!encoreConfigStore.isLoaded"
                @update:model-value="setCollection"
              />
            </div>
          </div>

          <div :class="{ 'opacity-50': !encoreConfigStore.isLoaded }">
            <div class="cursor-pointer" @click="openRetentionModal">
              <div class="flex items-center justify-between py-2.5">
                <div class="min-w-0">
                  <h2 class="text-base font-medium text-on-surface">
                    {{ $t('fas_data.retention_title') }}
                  </h2>
                  <p class="text-sm text-on-surface-variant mt-0.5">
                    {{ retentionLabel }}
                  </p>
                </div>
                <ChevronRightIcon class="w-5 h-5 text-on-surface-variant shrink-0 rtl:rotate-180" />
              </div>
            </div>
          </div>

          <InformationOutlineIcon class="text-on-surface-variant my-6" :size="22" />
          <p class="text-sm text-on-surface-variant leading-relaxed">
            {{ $t('fas_data.brief') }}
          </p>
        </div>
      </div>
    </div>

    <Modal
      :show="showRetentionModal"
      :title="$t('fas_data.retention_title')"
      @close="closeRetentionModal"
    >
      <div class="px-4">
        <div
          v-for="days in retentionOptions"
          :key="days"
          class="py-1"
        >
          <SelectionListItem
            :model-value="encoreConfigStore.fasDataRetentionDays"
            :value="days"
            name="fas-data-retention"
            :label="$t('fas_data.days', { days })"
            :disabled="!encoreConfigStore.isLoaded"
            @update:model-value="setRetention"
          />
        </div>
      </div>
      <template #actions>
        <button
          class="px-4 py-2 rounded-full text-primary font-medium hover:bg-primary/10 transition-colors"
          @click="closeRetentionModal"
        >
          {{ $t('common.ok') }}
        </button>
      </template>
    </Modal>
  </div>
</template>

<script setup>
import { computed, ref, onMounted, onBeforeUnmount } from 'vue'
import { useRouter, onBeforeRouteLeave } from 'vue-router'
import { useI18n } from 'vue-i18n'
import { useEncoreConfigStore } from '@/stores/EncoreConfig'
import { createDebouncedSave } from '@/helpers/Debounce'

import ArrowLeftIcon from '@/components/icons/ArrowLeft.vue'
import ChevronRightIcon from '@/components/icons/ChevronRight.vue'
import InformationOutlineIcon from '@/components/icons/InformationOutline.vue'
import Modal from '@/components/ui/Modal.vue'
import SelectionListItem from '@/components/ui/SelectionListItem.vue'
import ToggleSwitch from '@/components/ui/ToggleSwitch.vue'

const router = useRouter()
const { t } = useI18n()
const encoreConfigStore = useEncoreConfigStore()
const debouncedSave = createDebouncedSave(() => encoreConfigStore.saveConfig(), 500)

const showRetentionModal = ref(false)

const retentionOptions = computed(() => {
  const current = encoreConfigStore.fasDataRetentionDays
  return [...new Set([1, 3, 7, 14, 30, current])].filter((d) => d > 0).sort((a, b) => a - b)
})

const retentionLabel = computed(() => {
  const current = encoreConfigStore.fasDataRetentionDays
  return current > 0 ? t('fas_data.days', { days: current }) : t('fas_data.forever')
})

onMounted(async () => {
  try {
    if (!encoreConfigStore.isLoaded) {
      await encoreConfigStore.loadConfig()
    }
  } catch (error) {
    console.error('Failed to load FAS data settings:', error)
  }
})

onBeforeRouteLeave(async () => {
  await debouncedSave.flush()
})

onBeforeUnmount(async () => {
  await debouncedSave.flush()
})

function setCollection(enabled) {
  encoreConfigStore.setFasDataCollection(enabled)
  debouncedSave.trigger()
}

function openRetentionModal() {
  if (!encoreConfigStore.isLoaded) return
  showRetentionModal.value = true
}

function closeRetentionModal() {
  showRetentionModal.value = false
}

function setRetention(days) {
  if (!encoreConfigStore.isLoaded) return
  encoreConfigStore.setFasDataRetentionDays(days)
  debouncedSave.trigger()
  closeRetentionModal()
}
</script>

<template>
  <div class="page game-settings-page h-full flex flex-col overflow-hidden bg-surface">
    <div class="max-w-3xl mx-auto h-full flex flex-col w-full">
      <div class="flex-none p-5 mb-2 relative z-50">
        <div class="flex items-center justify-between">
          <div class="flex items-center gap-4">
            <button
              @click="$router.back()"
              class="text-on-surface hover:text-primary transition-colors"
            >
              <ArrowLeftIcon class="w-6 h-6 cursor-pointer rtl:rotate-180" />
            </button>
            <h1 class="text-xl font-semibold text-on-surface">
              {{ $t('game_settings.title') }}
            </h1>
          </div>

          <DropdownMenu>
            <template #trigger>
              <button
                class="p-2 -mr-2 rounded-full text-on-surface hover:bg-on-surface/10 transition-colors"
              >
                <DotsVertical />
              </button>
            </template>

            <template #content="{ close }">
              <MenuItem
                @click="
                  () => {
                    handleLaunchApp()
                    close()
                  }
                "
              >
                <template #icon>
                  <OpenInNew :size="20" />
                </template>
                {{ $t('game_settings.launch_app') }}
              </MenuItem>

              <MenuItem
                @click="
                  () => {
                    handleOpenAppInfo()
                    close()
                  }
                "
              >
                <template #icon>
                  <InformationOutline :size="20" />
                </template>
                {{ $t('game_settings.app_info') }}
              </MenuItem>
            </template>
          </DropdownMenu>
        </div>
      </div>

      <!-- Settings Content -->
      <div class="scrollbar-hidden pb-safe-nav flex-1 min-h-0 overflow-y-scroll">
        <div class="max-w-3xl mx-auto p-5 py-1">
          <div class="px-4 py-2 mb-1">
            <h2 class="text-sm font-medium text-on-surface-variant">
              {{ $t('game_settings.application') }}
            </h2>
          </div>

          <!-- App Info Section -->
          <div class="flex items-center gap-4 px-4 pb-4">
            <img
              :src="currentApp.icon"
              @error="handleImageError"
              class="w-10.5 h-10.5 rounded-full object-cover"
              :alt="currentApp.appName"
            />
            <div class="flex-1 min-w-0">
              <h3 class="text-base font-medium text-on-surface truncate">
                {{ currentApp.appName || currentApp.packageName }}
              </h3>
              <p
                v-if="currentApp.appName && currentApp.appName !== currentApp.packageName"
                class="allow-copy text-sm text-on-surface-variant truncate"
              >
                {{ currentApp.packageName }}
              </p>
            </div>
          </div>

          <!-- Enable Tweaks Section -->
          <div class="space-y-1.5 mb-4">
            <div class="md3-list">
              <RippleComponent class="md3-list-item" @click="toggleAppEnabled(!appSettings.isEnabled)">
                <div class="flex items-center justify-between gap-4 px-5 py-4">
                  <div class="flex items-center gap-4 min-w-0 flex-1">
                    <div
                      class="w-10 h-10 rounded-full bg-primary-container flex items-center justify-center shrink-0"
                    >
                      <Candy class="w-5 h-5 text-on-primary-container" />
                    </div>
                    <div class="flex-1 min-w-0">
                      <h3 class="text-sm font-medium text-on-surface">
                        {{ $t('game_settings.enable_tweaks') }}
                      </h3>
                    </div>
                  </div>
                  <div @click.stop @pointerdown.stop>
                    <ToggleSwitch
                      class="opacity-100!"
                      :model-value="appSettings.isEnabled"
                      @update:model-value="toggleAppEnabled"
                    />
                  </div>
                </div>
              </RippleComponent>
            </div>
          </div>

          <!-- Preferences Section -->
          <div class="px-4 py-2 mb-1">
            <h2
              class="text-sm font-medium text-on-surface-variant"
              :class="{ 'opacity-50': !appSettings.isEnabled }"
            >
              {{ $t('game_settings.preferences') }}
            </h2>
          </div>

          <div class="space-y-1.5 mb-4">
            <!-- Profile -->
            <div class="md3-list" :class="{ 'opacity-50': !appSettings.isEnabled }">
              <RippleComponent
                class="md3-list-item"
                :class="{ 'pointer-events-none': !appSettings.isEnabled }"
                :tabindex="appSettings.isEnabled ? 0 : -1"
                @click="openPresetModal"
              >
                <div class="flex items-center justify-between gap-4 px-5 py-4">
                  <div class="flex items-center gap-4 min-w-0 flex-1">
                    <div
                      class="w-10 h-10 rounded-full bg-primary-container flex items-center justify-center shrink-0"
                    >
                      <Tune class="w-5 h-5 text-on-primary-container" />
                    </div>
                    <div class="flex-1 min-w-0">
                      <h3 class="text-sm font-medium text-on-surface">
                        {{ $t('game_settings.profile') }}
                      </h3>
                      <p class="text-xs text-on-surface-variant mt-1">
                        {{ $t('game_settings.profile_description') }}
                      </p>
                    </div>
                  </div>
                  <div class="flex items-center gap-2 shrink-0">
                    <span class="text-sm text-on-surface-variant">{{ presetLabel }}</span>
                    <div
                      class="w-7 h-7 rounded-full bg-surface-dim flex items-center justify-center shrink-0"
                    >
                      <ChevronRightIcon
                        class="text-on-surface-variant shrink-0 rtl:rotate-180"
                        :size="22"
                      />
                    </div>
                  </div>
                </div>
              </RippleComponent>
            </div>

            <!-- Lite Mode -->
            <div class="md3-list" :class="{ 'opacity-50': isLiteModeLocked }">
              <RippleComponent
                class="md3-list-item"
                :class="{ 'pointer-events-none': isLiteModeLocked }"
                :tabindex="isLiteModeLocked ? -1 : 0"
                @click="toggleLiteMode"
              >
                <div class="flex items-center justify-between gap-4 px-5 py-4">
                  <div class="flex items-center gap-4 min-w-0 flex-1">
                    <div
                      class="w-10 h-10 rounded-full bg-primary-container flex items-center justify-center shrink-0"
                    >
                      <Feather class="w-5 h-5 text-on-primary-container" />
                    </div>
                    <div class="flex-1 min-w-0">
                      <h3 class="text-sm font-medium text-on-surface">
                        {{ $t('game_settings.lite_mode') }}
                      </h3>
                      <p class="text-xs text-on-surface-variant mt-1 line-clamp-2">
                        {{ $t('game_settings.lite_mode_description') }}
                      </p>
                    </div>
                  </div>
                  <div @click.stop @pointerdown.stop>
                    <ToggleSwitch
                      class="opacity-100!"
                      :model-value="liteModeSwitchValue"
                      :disabled="isLiteModeLocked"
                      @update:model-value="toggleLiteMode"
                    />
                  </div>
                </div>
              </RippleComponent>
            </div>

            <!-- DND Mode -->
            <div class="md3-list" :class="{ 'opacity-50': !appSettings.isEnabled }">
              <RippleComponent
                class="md3-list-item"
                :class="{ 'pointer-events-none': !appSettings.isEnabled }"
                :tabindex="appSettings.isEnabled ? 0 : -1"
                @click="toggleDndMode"
              >
                <div class="flex items-center justify-between gap-4 px-5 py-4">
                  <div class="flex items-center gap-4 min-w-0 flex-1">
                    <div
                      class="w-10 h-10 rounded-full bg-primary-container flex items-center justify-center shrink-0"
                    >
                      <NoEntry class="w-5 h-5 text-on-primary-container" />
                    </div>
                    <div class="flex-1 min-w-0">
                      <h3 class="text-sm font-medium text-on-surface">
                        {{ $t('game_settings.dnd_mode') }}
                      </h3>
                      <p class="text-xs text-on-surface-variant mt-1 line-clamp-2">
                        {{ $t('game_settings.dnd_mode_description') }}
                      </p>
                    </div>
                  </div>
                  <div @click.stop @pointerdown.stop>
                    <ToggleSwitch
                      class="opacity-100!"
                      :model-value="appSettings.enable_dnd"
                      :disabled="!appSettings.isEnabled"
                      @update:model-value="toggleDndMode"
                    />
                  </div>
                </div>
              </RippleComponent>
            </div>
          </div>
        </div>
      </div>
    </div>

    <Modal :show="showPresetModal" :title="$t('game_settings.profile')" @close="closePresetModal">
      <div class="px-4">
        <div v-for="option in presetOptions" :key="option.value" class="py-1">
          <SelectionListItem
            :model-value="appSettings.preset"
            :value="option.value"
            :name="presetGroupName"
            :label="$t(option.label)"
            :disabled="!appSettings.isEnabled"
            @update:model-value="setPreset"
          />
        </div>
      </div>
      <template #actions>
        <button
          class="px-4 py-2 rounded-full text-primary font-medium hover:bg-primary/10 transition-colors"
          @click="closePresetModal"
        >
          {{ $t('common.ok') }}
        </button>
      </template>
    </Modal>
  </div>
</template>

<script setup>
import { ref, computed, watch, onMounted, onBeforeUnmount, shallowRef, useId } from 'vue'
import { useRoute, useRouter, onBeforeRouteLeave } from 'vue-router'
import { useI18n } from 'vue-i18n'
import { useGamesStore } from '@/stores/Games'
import { useEncoreConfigStore } from '@/stores/EncoreConfig'
import * as KernelSU from '@/helpers/KernelSU'
import { createDebouncedSave } from '@/helpers/Debounce'

import DropdownMenu from '@/components/ui/DropdownMenu.vue'
import MenuItem from '@/components/ui/MenuItem.vue'

import SelectionListItem from '@/components/ui/SelectionListItem.vue'
import Modal from '@/components/ui/Modal.vue'
import RippleComponent from '@/components/ui/Ripple.vue'
import ToggleSwitch from '@/components/ui/ToggleSwitch.vue'
import ArrowLeftIcon from '@/components/icons/ArrowLeft.vue'
import Candy from '@/components/icons/Candy.vue'
import ChevronRightIcon from '@/components/icons/ChevronRight.vue'
import DotsVertical from '@/components/icons/DotsVertical.vue'
import Feather from '@/components/icons/Feather.vue'
import NoEntry from '@/components/icons/NoEntry.vue'
import Tune from '@/components/icons/Tune.vue'
import InformationOutline from '@/components/icons/InformationOutline.vue'
import OpenInNew from '@/components/icons/OpenInNew.vue'

const route = useRoute()
const router = useRouter()
const { t } = useI18n()
const gamesStore = useGamesStore()
const encoreConfigStore = useEncoreConfigStore()

const presetOptions = [
  { value: 'performance', label: 'profiles.performance' },
  { value: 'balance', label: 'profiles.balanced' },
  { value: 'powersave', label: 'profiles.powersave' },
]
const presetGroupName = `game-preset-${useId()}`
const defaultSettings = {
  isEnabled: false,
  preset: 'performance',
  lite_mode: false,
  enable_dnd: false,
}

const appSettings = shallowRef({ ...defaultSettings })

const showPresetModal = ref(false)

const presetLabel = computed(() => {
  const option = presetOptions.find((o) => o.value === appSettings.value.preset)
  return option ? t(option.label) : ''
})

const currentApp = ref({})
const originalSettings = ref({})
const isGlobalLiteModeEnabled = ref(false)

const debouncedSave = createDebouncedSave(saveSettings, 500)

const isLiteModeLocked = computed(
  () =>
    !appSettings.value.isEnabled ||
    appSettings.value.preset !== 'performance' ||
    isGlobalLiteModeEnabled.value,
)

const liteModeSwitchValue = computed(() => {
  if (!appSettings.value.isEnabled || appSettings.value.preset !== 'performance') {
    return false
  }

  if (isGlobalLiteModeEnabled.value) {
    return true
  }

  return appSettings.value.lite_mode
})

watch(appSettings, () => {
  debouncedSave.trigger()
})

watch(
  () => route.params.packageName,
  async (newPackageName, oldPackageName) => {
    if (newPackageName && newPackageName !== oldPackageName) {
      await debouncedSave.flush()
      loadAppData(newPackageName)
    }
  },
  { immediate: true },
)

onMounted(async () => {
  await loadGlobalConfig()
})

onBeforeRouteLeave(async (to, from, next) => {
  await debouncedSave.flush()
  next()
})

onBeforeUnmount(async () => {
  await debouncedSave.flush()
})

async function loadGlobalConfig() {
  try {
    if (!encoreConfigStore.isLoaded) {
      await encoreConfigStore.loadConfig()
    }
    isGlobalLiteModeEnabled.value = encoreConfigStore.isLiteModeEnabled
  } catch (error) {
    console.error('Failed to load global config:', error)
    isGlobalLiteModeEnabled.value = false
  }
}

async function loadAppData(packageName = null) {
  const targetPackageName = packageName || route.params.packageName
  if (!targetPackageName) return router.push('/games')

  currentApp.value = {}
  appSettings.value = { ...defaultSettings }

  // First try to get from store
  const fromStore = gamesStore.userApps.find((a) => a.packageName === targetPackageName)
  if (fromStore) {
    currentApp.value = fromStore
  } else {
    try {
      // Try to get app info and icon
      const [info, icon] = await Promise.allSettled([
        KernelSU.getAppLabel(targetPackageName),
        KernelSU.getAppIcon(targetPackageName, 100),
      ])

      // Use results if successful, otherwise use fallbacks
      const appName = info.status === 'fulfilled' ? info.value : targetPackageName
      const appIcon =
        icon.status === 'fulfilled' && icon.value ? icon.value : '/fallback_app_icon.avif'

      currentApp.value = {
        packageName: targetPackageName,
        appName,
        icon: appIcon,
      }
    } catch {
      // Just use package name and fallback icon
      currentApp.value = {
        packageName: targetPackageName,
        appName: targetPackageName,
        icon: '/fallback_app_icon.avif',
      }
    }
  }

  loadAppSettings()
  originalSettings.value = { ...appSettings.value }
}

function loadAppSettings() {
  const cfg = gamesStore.gamelistConfig[currentApp.value.packageName] || {}
  appSettings.value = {
    isEnabled: currentApp.value.packageName in gamesStore.gamelistConfig,
    preset: presetOptions.some((o) => o.value === cfg.preset) ? cfg.preset : 'performance',
    lite_mode: !!cfg.lite_mode,
    enable_dnd: !!cfg.enable_dnd,
  }
}

function toggleAppEnabled(newValue) {
  appSettings.value = {
    isEnabled: newValue,
    preset: newValue ? appSettings.value.preset : 'performance',
    lite_mode: newValue ? appSettings.value.lite_mode : false,
    enable_dnd: newValue ? appSettings.value.enable_dnd : false,
  }
}

function setPreset(preset) {
  if (appSettings.value.isEnabled && appSettings.value.preset !== preset) {
    appSettings.value = { ...appSettings.value, preset }
    closePresetModal()
  }
}

function openPresetModal() {
  if (!appSettings.value.isEnabled) return
  showPresetModal.value = true
}

function closePresetModal() {
  showPresetModal.value = false
}

function toggleLiteMode() {
  if (!isLiteModeLocked.value) {
    appSettings.value = {
      ...appSettings.value,
      lite_mode: !appSettings.value.lite_mode,
    }
  }
}

function toggleDndMode() {
  if (appSettings.value.isEnabled) {
    appSettings.value = {
      ...appSettings.value,
      enable_dnd: !appSettings.value.enable_dnd,
    }
  }
}

function handleLaunchApp() {
  if (currentApp.value && currentApp.value.packageName) {
    KernelSU.launchApp(currentApp.value.packageName)
  }
}

function handleOpenAppInfo() {
  if (currentApp.value && currentApp.value.packageName) {
    KernelSU.openAppInfo(currentApp.value.packageName)
  }
}

async function saveSettings() {
  const settings = appSettings.value
  const original = originalSettings.value
  const settingsUnchanged =
    Object.keys(settings).length === Object.keys(original).length &&
    Object.keys(settings).every((key) => settings[key] === original[key])
  if (settingsUnchanged) return

  const pkg = currentApp.value.packageName
  if (!pkg) return

  try {
    if (appSettings.value.isEnabled) {
      await gamesStore.updateAppConfig(pkg, {
        preset: appSettings.value.preset,
        lite_mode: appSettings.value.lite_mode,
        enable_dnd: appSettings.value.enable_dnd,
      })
    } else {
      await gamesStore.updateAppConfig(pkg, null)
    }

    originalSettings.value = { ...appSettings.value }
    console.log('Settings saved successfully for:', pkg)
  } catch (e) {
    console.error('saveSettings failed', e)
  }
}

function handleImageError(e) {
  e.target.src = '/app_icon_fallback.avif'
}
</script>

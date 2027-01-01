import { defineStore } from 'pinia'
import { ref, computed } from 'vue'

import * as KernelSU from '@/helpers/KernelSU'

import { useHomeStore } from '@/stores/Home'

export const useEncoreConfigStore = defineStore('encoreConfig', () => {
  const config = ref(null)

  const homeStore = useHomeStore()
  const preferences = computed(() => config.value?.preferences)

  const isLiteModeEnabled = computed(() => config.value?.preferences?.enforce_lite_mode ?? false)
  const logLevel = computed(() => config.value?.preferences?.log_level ?? 3)
  const isDeviceMitigationEnabled = computed(
    () => config.value?.preferences?.use_device_mitigation ?? false,
  )
  const isDisableTweaksEnabled = computed(() => config.value?.preferences?.disable_tweaks ?? false)
  const isFasDataCollectionEnabled = computed(
    () => config.value?.preferences?.fas_verbose_data_collection ?? false,
  )
  // 4 is the daemon's fallback when the key is missing
  const fasDataRetentionDays = computed(
    () => config.value?.preferences?.fas_verbose_data_retention_days ?? 4,
  )
  const isLoaded = computed(() => config.value !== null)

  const configPath = '/data/adb/.config/encore/config.json'

  async function loadConfig() {
    try {
      const content = await KernelSU.readFile(configPath)
      config.value = JSON.parse(content)
      console.log('Encore config loaded successfully')
      return config.value
    } catch (error) {
      console.error('Failed to load encore config:', error)
      config.value = null
      throw error
    }
  }

  async function saveConfig() {
    if (!config.value) {
      throw new Error('Config not loaded')
    }

    try {
      const configString = JSON.stringify(config.value, null, 2)
      await KernelSU.writeFile(configPath, configString)
      console.log('Encore config saved successfully')
      return true
    } catch (error) {
      console.error('Failed to save encore config:', error)
      throw error
    }
  }

  function ensureConfigStructure() {
    if (!config.value) {
      throw new Error('Config not loaded')
    }

    if (!config.value.preferences) {
      config.value.preferences = {}
    }
    if (config.value.preferences.use_device_mitigation === undefined) {
      config.value.preferences.use_device_mitigation = false
    }
    if (config.value.preferences.disable_tweaks === undefined) {
      config.value.preferences.disable_tweaks = false
    }
    if (config.value.preferences.enforce_lite_mode === undefined) {
      config.value.preferences.enforce_lite_mode = false
    }
    if (config.value.preferences.log_level === undefined) {
      config.value.preferences.log_level = 5
    }
  }

  function setLiteMode(enabled) {
    ensureConfigStructure()
    config.value.preferences.enforce_lite_mode = enabled
  }

  function setLogLevel(level) {
    if (level < 0 || level > 5) {
      throw new Error('Log level must be between 0 and 5')
    }

    ensureConfigStructure()
    config.value.preferences.log_level = level
  }

  function setDeviceMitigation(enabled) {
    ensureConfigStructure()
    config.value.preferences.use_device_mitigation = enabled
  }

  function setDisableTweaks(enabled) {
    ensureConfigStructure()
    config.value.preferences.disable_tweaks = enabled
  }

  function setFasDataCollection(enabled) {
    ensureConfigStructure()
    config.value.preferences.fas_verbose_data_collection = enabled
  }

  function setFasDataRetentionDays(days) {
    ensureConfigStructure()
    config.value.preferences.fas_verbose_data_retention_days = days
  }

  function updateConfig(newConfig) {
    if (!config.value) {
      throw new Error('Config not loaded')
    }

    config.value = {
      ...config.value,
      ...newConfig,
      preferences: {
        ...config.value.preferences,
        ...(newConfig.preferences || {}),
      },
      cpu_governor: {
        ...config.value.cpu_governor,
        ...(newConfig.cpu_governor || {}),
      },
    }
  }

  return {
    config,

    preferences,
    isLiteModeEnabled,
    logLevel,
    isDeviceMitigationEnabled,
    isDisableTweaksEnabled,
    isFasDataCollectionEnabled,
    fasDataRetentionDays,
    isLoaded,

    loadConfig,
    saveConfig,
    setLiteMode,
    setLogLevel,
    setDeviceMitigation,
    setDisableTweaks,
    setFasDataCollection,
    setFasDataRetentionDays,
    updateConfig,
  }
})

<template>
  <Ripple
    class="selection-list-item w-full flex items-center gap-4 px-4 py-3 rounded-2xl transition-colors duration-150"
    :class="[
      modelValue === value
        ? 'bg-secondary-container text-on-secondary-container'
        : 'text-on-surface hover:bg-on-surface/8',
      { 'pointer-events-none opacity-50': disabled },
    ]"
    :tabindex="disabled ? -1 : 0"
    role="radio"
    :aria-checked="modelValue === value"
    :aria-label="label"
    @click="select"
  >
    <span class="flex-1 min-w-0 text-base select-none truncate">
      {{ label }}
    </span>
    <RadioButton
      :model-value="modelValue"
      :value="value"
      :name="name"
      :disabled="disabled"
      :color="modelValue === value ? 'secondary' : 'primary'"
      @update:model-value="select"
      @click.stop.prevent
    />
  </Ripple>
</template>

<script setup>
import Ripple from '@/components/ui/Ripple.vue'
import RadioButton from '@/components/ui/RadioButton.vue'

const props = defineProps({
  modelValue: [String, Number, Boolean],
  value: [String, Number, Boolean],
  name: {
    type: String,
    required: true,
  },
  label: {
    type: String,
    default: '',
  },
  disabled: {
    type: Boolean,
    default: false,
  },
})

const emit = defineEmits(['update:modelValue'])

function select() {
  if (!props.disabled && props.modelValue !== props.value) {
    emit('update:modelValue', props.value)
  }
}
</script>

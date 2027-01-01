<template>
  <div class="progress position-relative form-control p-0" style="height: 2.25rem">
    <div
      class="progress-bar"
      role="progressbar"
      :style="{ width: percent + '%' }"
      :aria-valuenow="percent"
      aria-valuemin="0"
      aria-valuemax="100"
    ></div>
    <span class="position-absolute w-100 h-100 d-flex align-items-center justify-content-center text-dark small">{{ percent.toFixed(2) }}%</span>
  </div>
</template>

<script>
export default {
  name: "UsageBar",
  props: {
    value: { type: Number, default: 0 }
  },
  computed: {
    percent() {
      const v = Number(this.value) || 0;
      return Math.min(100, Math.max(0, v));
    }
  }
};
</script>

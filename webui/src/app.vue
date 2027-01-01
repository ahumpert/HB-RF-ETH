<template>
  <div class="container" style="max-width: 600px">
    <Header></Header>
    <router-view></router-view>
  </div>
</template>

<script>
import Header from "./header.vue";

export default {
  name: "App",
  components: {
    Header
  }
};
</script>

<style>
/* Bootstrap 5 dropped .form-group spacing used by the Bootstrap 4 layout */
.b-form-group {
  margin-bottom: 1rem;
}

.b-form-group .form-text {
  display: block;
}
</style>

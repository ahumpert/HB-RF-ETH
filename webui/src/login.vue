<template>
  <b-card
    :header="t('title')"
    header-tag="h6"
    header-bg-variant="secondary"
    header-text-variant="white"
    class="mb-3"
  >
    <b-form @submit.stop.prevent="loginClick">
      <b-form-group :label="t('password')" label-cols-sm="4">
        <b-form-input
          type="password"
          autocomplete="current-password"
          v-model="v$.password.$model"
          :state="validateState('password')"
        ></b-form-input>
      </b-form-group>
      <b-alert variant="danger" v-model="showError" dismissible>{{ t('loginError') }}</b-alert>
      <b-form-group label-cols-sm="9">
        <b-button
          type="submit"
          variant="primary"
          class="w-100"
          :disabled="password == null || password == '' || busy"
        >{{ t('login') }}</b-button>
      </b-form-group>
    </b-form>
  </b-card>
</template>

<script>
import { useI18n } from "vue-i18n";
import { useVuelidate } from "@vuelidate/core";
import { required } from "@vuelidate/validators";

export default {
  name: "Login",
  setup() {
    const { t } = useI18n({
      messages: {
        de: {
          title: "Bitte anmelden",
          password: "Passwort",
          login: "Anmelden",
          loginError: "Anmelden war nicht erfolgreich."
        },
        en: {
          title: "Please log in",
          password: "Password",
          login: "Login",
          loginError: "Login was not successful."
        }
      }
    });
    return { t, v$: useVuelidate() };
  },
  data() {
    return {
      password: "",
      showError: false,
      busy: false
    };
  },
  validations() {
    return {
      password: { required }
    };
  },
  methods: {
    validateState(name) {
      const { $dirty, $error } = this.v$[name];
      return $dirty && $error ? false : null;
    },
    loginClick() {
      if (!this.password || this.busy) return;

      this.showError = false;
      this.busy = true;
      this.$store.dispatch("login/tryLogin", this.password).then(
        () => {
          this.busy = false;
          this.$router.push(this.$route.query.redirect || "/");
        },
        () => {
          this.busy = false;
          this.showError = true;
        }
      );
    }
  }
};
</script>

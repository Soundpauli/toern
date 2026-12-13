/* Shared 32×16 dimensions for chapter copy and LED previews. */
(function () {
  "use strict";
  function apply() {
    document.documentElement.dataset.matrixWidth = "32";
    document.documentElement.style.setProperty("--matrix-ratio", 2);
    document.querySelectorAll("[data-hb-steps]").forEach(function (el) { el.textContent = 32; });
    document.querySelectorAll("[data-hb-pages]").forEach(function (el) { el.textContent = 8; });
    document.querySelectorAll("[data-hb-size]").forEach(function (el) { el.textContent = "32 × 16"; });
  }
  window.HBLayout = {
    refresh: apply,
    width: 32,
    mount: apply
  };
  apply();
  document.addEventListener("DOMContentLoaded", apply);
})();

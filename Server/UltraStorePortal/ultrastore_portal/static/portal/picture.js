/* The picture of an identity document, prepared on the person's own device
   before anything is sent (templates/verify/case.html, data-prepare-picture):

   - it is drawn on a canvas, no larger than it takes to read it, which
     leaves behind what a camera writes beside a picture;
   - "Copy for UltraVerify" and the date go across it;
   - the person covers the document's number: what is covered is black in the
     picture that is sent, not a layer over it;
   - it is sent only when something was covered, or the person said that no
     number is to be seen.

   The server makes the picture anew once more and puts a line under it
   (verify/methods/picture.py). Without this script the page says to cover the
   number before taking the picture. Apps/UltraVerify/ui does the same.

   Version: 0.1.0 */
(function () {
  "use strict";

  var SIDE = 2400, LEAST = 12;

  function prepare(form) {
    var input = form.querySelector("[data-picture]"), box = form.querySelector("[data-prepare]");
    var canvas = box.querySelector("canvas"), problem = box.querySelector("[data-problem]"), bare = box.querySelector("[data-bare]");
    var button = form.querySelector("button:not([type=button])");
    var picture = null, covers = [], drag = null, ready = false;

    function draw() {
      var context = canvas.getContext("2d"), size = Math.max(18, Math.round(canvas.width / 22));
      context.drawImage(picture, 0, 0, canvas.width, canvas.height);
      context.save();
      context.translate(canvas.width / 2, canvas.height / 2);
      context.rotate(-Math.atan2(canvas.height, canvas.width) / 2);
      context.font = "600 " + size + "px sans-serif";
      context.textAlign = "center";
      context.lineWidth = Math.max(2, size / 9);
      for (var row = -1; row <= 1; row++) {
        context.strokeStyle = "rgba(255, 255, 255, .55)";
        context.strokeText(form.dataset.stamp, 0, row * canvas.height / 3);
        context.fillStyle = "rgba(160, 0, 0, .55)";
        context.fillText(form.dataset.stamp, 0, row * canvas.height / 3);
      }
      context.restore();
      context.fillStyle = "#000";
      covers.concat(drag ? [drag] : []).forEach(function (cover) { context.fillRect(cover.x, cover.y, cover.w, cover.h); });
    }

    function at(event) {
      var where = canvas.getBoundingClientRect();
      return { x: (event.clientX - where.left) * canvas.width / where.width, y: (event.clientY - where.top) * canvas.height / where.height };
    }

    function say(text) { problem.textContent = text; }

    input.addEventListener("change", function () {
      var file = input.files[0];
      if (ready) { ready = false; return; }   // the prepared picture, put there below
      covers = []; picture = null; bare.checked = false; say("");   // it was said of the picture before
      box.hidden = true;
      if (!file) return;
      var image = new Image(), address = URL.createObjectURL(file);
      image.onload = function () {
        var scale = Math.min(1, SIDE / Math.max(image.naturalWidth, image.naturalHeight));
        canvas.width = Math.round(image.naturalWidth * scale);
        canvas.height = Math.round(image.naturalHeight * scale);
        picture = image;
        box.hidden = false;
        draw();
        URL.revokeObjectURL(address);
      };
      image.onerror = function () {
        URL.revokeObjectURL(address);
        box.hidden = false; canvas.width = canvas.height = 0;
        say("This browser cannot open that picture. Choose a JPEG or a PNG.");
      };
      image.src = address;
    });

    canvas.addEventListener("pointerdown", function (event) {
      if (!picture) return;
      var from = at(event);
      drag = { x: from.x, y: from.y, w: 0, h: 0, from: from };
      canvas.setPointerCapture(event.pointerId);
      event.preventDefault();
    });
    canvas.addEventListener("pointermove", function (event) {
      if (!drag) return;
      var to = at(event);
      drag.x = Math.min(drag.from.x, to.x); drag.y = Math.min(drag.from.y, to.y);
      drag.w = Math.abs(to.x - drag.from.x); drag.h = Math.abs(to.y - drag.from.y);
      draw();
    });
    function up() {
      if (!drag) return;
      if (drag.w >= LEAST && drag.h >= LEAST) { covers.push(drag); say(""); }
      drag = null;
      draw();
    }
    canvas.addEventListener("pointerup", up);
    canvas.addEventListener("pointercancel", up);

    canvas.addEventListener("keydown", function (event) {
      if (!picture) return;
      var last = covers[covers.length - 1], step = Math.max(4, canvas.width / 60);
      var moves = { ArrowLeft: [-step, 0], ArrowRight: [step, 0], ArrowUp: [0, -step], ArrowDown: [0, step] }[event.key];
      if (event.key === "Enter") covers.push({ x: canvas.width * .35, y: canvas.height * .45, w: canvas.width * .3, h: canvas.height * .1 });
      else if ((event.key === "Delete" || event.key === "Backspace") && last) covers.pop();
      else if (moves && last && event.shiftKey) { last.w = Math.max(LEAST, last.w + moves[0]); last.h = Math.max(LEAST, last.h + moves[1]); }
      else if (moves && last) { last.x += moves[0]; last.y += moves[1]; }
      else return;
      event.preventDefault();
      draw();
    });
    box.querySelector("[data-undo]").addEventListener("click", function () { covers.pop(); if (picture) draw(); });

    form.addEventListener("submit", function (event) {
      if (!input.files.length || form.dataset.prepared) return;   // the browser asks for the file itself
      event.preventDefault();
      if (!picture) { say("Choose a JPEG or a PNG."); return; }
      if (!covers.length && !bare.checked) { say("Cover the document's number first, or say that none is to be seen."); canvas.focus(); return; }
      button.disabled = true;
      canvas.toBlob(function (blob) {
        var made = new DataTransfer();
        made.items.add(new File([blob], "document.jpg", { type: "image/jpeg" }));
        ready = true;
        input.files = made.files;
        setTimeout(function () { ready = false; }, 0);
        form.dataset.prepared = "1";
        form.submit();
      }, "image/jpeg", 0.9);
    });
  }

  document.querySelectorAll("form[data-prepare-picture]").forEach(prepare);
})();

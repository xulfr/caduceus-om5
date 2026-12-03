'use strict';

importScripts('app.js', 'cube-stack.js', 'fit-recipe.js');

self.onmessage = ({ data: layers }) => {
  try {
    self.postMessage(FitRecipe.fit({ layers, render, blank, applyStack: CubeStack.applyStack }));
  } catch (error) {
    self.postMessage({ errorMessage: error.message });
  }
};

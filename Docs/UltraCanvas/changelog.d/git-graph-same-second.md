- **A Git graph shows a commit above its parent also when both were made in
  the same second.** `UltraCanvasGitRepository` ordered such commits by their
  hash, so a parent that is itself the tip of a branch could come first.

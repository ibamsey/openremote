# Contributing to OpenRemote

Thank you for your interest in contributing to OpenRemote! This document provides guidelines for contributing to the project.

## Code of Conduct

- Be respectful and considerate
- Focus on constructive feedback
- Help maintain code quality and documentation

## How to Contribute

### Reporting Issues

Before creating an issue, please:
1. Check existing issues to avoid duplicates
2. Search documentation for solutions
3. Include relevant information:
   - Hardware configuration (ESP32-S3 model, display type)
   - Firmware version
   - Serial output logs
   - Steps to reproduce
   - Expected vs. actual behavior

Use the [GitHub issue templates](.github/ISSUE_TEMPLATE/) when creating issues.

### Submitting Pull Requests

1. **Fork the repository** and create a feature branch
2. **Follow coding standards** - see [Coding Standards](docs/coding_standards.md)
3. **Write clear commit messages** - see commit message format below
4. **Test your changes** - ensure code compiles and basic functionality works
5. **Update documentation** if your changes affect user-facing features
6. **Submit the pull request** with a clear description

### Code Style

All code must follow the [Coding Standards](docs/coding_standards.md):

- **File headers**: Include GPL v3.0 copyright notice with proper format
- **Naming conventions**: camelCase for functions/variables, PascalCase for classes
- **Comments**: Clear, concise, and helpful
- **Thread safety**: Document thread safety considerations
- **EEZ Studio compatibility**: Never edit files in `src/ui/` (they are regenerated)

### Testing Requirements

- Code must compile without errors or warnings
- Basic functionality should be verified
- For WiFi/SignalK changes, test connection stability
- For UI changes, verify display updates correctly

### Commit Message Format

Use clear, descriptive commit messages:

```
Short summary (50 chars or less)

More detailed explanation if needed. Wrap to 72 characters.
Explain what and why, not how.

- Bullet points for multiple changes
- Reference issue numbers: Fixes #123
```

Examples:
- `Add security warnings to config.h for default password`
- `Update LICENSE copyright to match source files`
- `Fix WiFi reconnection timeout handling`

### Pull Request Checklist

Before submitting, ensure:

- [ ] Code follows [Coding Standards](docs/coding_standards.md)
- [ ] File headers include proper copyright notice
- [ ] Code compiles without errors
- [ ] Basic functionality tested
- [ ] Documentation updated (if needed)
- [ ] No breaking changes (or clearly documented)
- [ ] Commit messages are clear and descriptive

## Development Workflow

### Setting Up Development Environment

1. Clone the repository:
   ```bash
   git clone https://github.com/ibamsey/openremote.git
   cd openremote
   ```

2. Install PlatformIO dependencies (automatically handled on first build)

3. For UI development, install [EEZ Studio](https://www.envox.com/eez/eez-studio/)

### Building and Testing

```bash
# Build firmware
pio run -e esp32-s3-devkitc-1

# Upload to device
pio run -e esp32-s3-devkitc-1 -t upload

# Monitor serial output
pio device monitor -e esp32-s3-devkitc-1
```

### Code Organization

- **`src/ui/`**: EEZ Studio generated code (DO NOT EDIT)
- **`src/user/`**: Custom code (safe to edit)
- **`include/`**: Header files
- **`docs/`**: Documentation

See [Project Structure](README.md#project-structure) for details.

## Areas for Contribution

- Bug fixes and improvements
- Documentation improvements
- Additional SignalK instrument support
- Performance optimizations
- Code quality improvements
- Test coverage

## Questions?

- Check the [Documentation Overview](docs/overview.md)
- Review [Architecture Decision Records](docs/adr/) for design context
- Open an issue for questions or discussions

Thank you for contributing to OpenRemote!

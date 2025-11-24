Import("env")
import os
from os.path import join, isfile
from glob import glob

# Don't prompt when IDEs dump integration data
if env.IsIntegrationDump():
    Return()

# Discover all .env files (except .env.example)
project_dir = env.get("PROJECT_DIR")
env_files = glob(join(project_dir, ".env*"))
# Filter out .env.example and keep only .env files
env_files = [f for f in env_files if not f.endswith(".env.example") and isfile(f)]

env_vars = {}

# Determine which .env file to use
env_file = ""

if len(env_files) == 0:
    print("No .env files found in the project directory.")
    print("Please create a .env file based on .env.example")
elif len(env_files) == 1:
    env_file = env_files[0]
    print(f"Found one .env file: {os.path.basename(env_file)}")
else:
    # Multiple .env files found - ask user to select
    print("\nMultiple .env files found:")
    for i, f in enumerate(env_files, 1):
        print(f"  {i}. {os.path.basename(f)}")
    
    # Check if there's an environment variable to auto-select
    auto_select = os.environ.get("PLATFORMIO_ENV_FILE")
    if auto_select:
        matching = [f for f in env_files if os.path.basename(f) == auto_select]
        if matching:
            env_file = matching[0]
            print(f"\nAuto-selected (via PLATFORMIO_ENV_FILE): {os.path.basename(env_file)}")
        else:
            print(f"\nWarning: PLATFORMIO_ENV_FILE={auto_select} not found.")
    
    # If not auto-selected, check for default .env
    if not env_file:
        default_env = join(project_dir, ".env")
        if default_env in env_files:
            env_file = default_env
            print("\nUsing default: .env")
        else:
            # Prompt user to select with validation loop
            while not env_file:
                print("\nEnter the number of the .env file to use:")
                try:
                    selection = input().strip()
                    selected_index = int(selection) - 1
                    if 0 <= selected_index < len(env_files):
                        env_file = env_files[selected_index]
                        print(f"Selected: {os.path.basename(env_file)}")
                    else:
                        print(f"Invalid selection. Please enter a number between 1 and {len(env_files)}.")
                except (ValueError, EOFError) as e:
                    if isinstance(e, EOFError):
                        print(f"\nNo input received. Using first file: {os.path.basename(env_files[0])}")
                        env_file = env_files[0]
                        break
                    print(f"Invalid input. Please enter a valid number between 1 and {len(env_files)}.")

if env_file:
    print(f"Loading environment variables from: {os.path.basename(env_file)}")

if isfile(env_file):
    try:
        with open(env_file, "r") as f:
            for line in f:
                line = line.strip()
                if line and not line.startswith("#") and "=" in line:
                    key, value = line.split("=", 1)
                    key = key.strip()
                    value = value.strip()
                    # Remove quotes if present
                    if value.startswith('"') and value.endswith('"'):
                        value = value[1:-1]
                    elif value.startswith("'") and value.endswith("'"):
                        value = value[1:-1]
                    env_vars[key] = value
        
        # Export to system environment for platformio.ini to use (OTA config)
        for key, value in env_vars.items():
            os.environ[key] = value
        
        print(f"PIOENV: {env.get('PIOENV')}")
        
        # Update upload configuration for OTA environment
        if "ota" in env.get("PIOENV"):
            print("Configuring OTA upload settings...")
            
            if "OTA_UPLOAD_PORT" in env_vars:
                env.Replace(UPLOAD_PORT=env_vars["OTA_UPLOAD_PORT"])
            
            upload_flags = []
            if "OTA_PORT" in env_vars:
                upload_flags.append("--port=%s" % env_vars["OTA_PORT"])
            if "OTA_PASSWORD" in env_vars:
                upload_flags.append("--auth=%s" % env_vars["OTA_PASSWORD"])
            
            if upload_flags:
                env.Replace(UPLOAD_FLAGS=upload_flags)
        
        # Auto-generate build flags from all variables in .env
        # For strings with spaces, we need to escape them properly
        def escape_define(value):
            # Replace spaces with escaped spaces for the preprocessor
            return value.replace(' ', '\\ ')
        
        build_flags = []
        for key, value in env_vars.items():
            # Check if value is numeric
            if value.isdigit():
                # Numeric value - no quotes needed
                build_flags.append('-D%s=%s' % (key, value))
            else:
                # String value - add quotes and escape spaces
                build_flags.append('-D%s=\\"%s\\"' % (key, escape_define(value)))
        
        env.Append(BUILD_FLAGS=build_flags)
        print("Environment variables loaded from .env file")
    except Exception as e:
        print(f"Error loading .env file: {e}")
else:
    print(".env file not found. Using default values or system environment variables.")

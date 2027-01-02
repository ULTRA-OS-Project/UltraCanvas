## Server/UltraStorePortal/ultrastore_portal/accounts/shield.py
over: the limits of the pages and the API are counted here; remembering, again: a try a request's rollback took away is counted again; place_of: an IPv6 address is counted as its /64

## Server/UltraStorePortal/ultrastore_portal/api/feedback.py
route: what a refused request counted towards a limit stays counted (accounts/shield.py)

## Server/UltraStorePortal/ultrastore_portal/identity/views.py
a client's wrong secrets are counted in the database (accounts/shield.py)

## Server/UltraStorePortal/ultrastore_portal/promote/services.py
the burst of clicks from one address and a showing told twice are counted in the database (accounts/shield.py)

## Server/UltraStorePortal/ultrastore_portal/web/utils.py
too_many counts in the database (accounts/shield.py), not in one worker's memory

## Server/UltraStorePortal/ultrastore_portal/api/operators.py
signin raises its refusals again: route keeps what a refused try counted

## Server/UltraStorePortal/ultrastore_portal/web/affiliates.py
## Server/UltraStorePortal/ultrastore_portal/api/affiliates.py
the tries at the phone's code are counted by the network (shield.tries)

## Server/UltraStorePortal/ultrastore_portal/api/recovery.py
what is asked without a sign-in is counted by the network, in the database (shield.tries)
